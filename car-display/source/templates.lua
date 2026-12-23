-- The templates of the Car Display plugin, which `require('car-display.templates')` loads: the kinds of templates, the categories of CarPlay and of Android for Cars with the templates that each allows, and the checks of each description, whose sentences the README lists, so every platform receives a template that its category allows and the native parts only build it.
local Templates = {}

Templates.kKinds = {'list', 'grid', 'tabs', 'information', 'pointsOfInterest', 'map', 'search', 'voiceControl', 'alert', 'actionSheet', 'nowPlaying'}
Templates.kModal = {alert = true, actionSheet = true, voiceControl = true}
Templates.kTabs = {list = true, grid = true, information = true}
Templates.kStyles = {default = true, confirm = true, cancel = true, destructive = true}
Templates.kLayouts = {leading = true, twoColumns = true}
Templates.kAccessories = {none = true, disclosure = true}

-- The category of the app on each platform, by the identifier that the parameter of the plugin names: the CarPlay entitlement that Apple grants on iOS and the category of the car app service on Android.
Templates.kCarPlayCategories = {
    ['com.apple.developer.carplay-audio'] = 'audio',
    ['com.apple.developer.carplay-video'] = 'video',
    ['com.apple.developer.carplay-communication'] = 'communication',
    ['com.apple.developer.carplay-maps'] = 'navigation',
    ['com.apple.developer.carplay-charging'] = 'charging',
    ['com.apple.developer.carplay-fueling'] = 'fueling',
    ['com.apple.developer.carplay-parking'] = 'parking',
    ['com.apple.developer.carplay-quick-ordering'] = 'quickOrdering',
    ['com.apple.developer.carplay-driving-task'] = 'drivingTask',
    ['com.apple.developer.carplay-public-safety'] = 'publicSafety',
    ['com.apple.developer.carplay-voice-based-conversation'] = 'voiceConversation',
}

Templates.kAndroidCategories = {
    ['androidx.car.app.category.NAVIGATION'] = 'navigation',
    ['androidx.car.app.category.POI'] = 'pointsOfInterest',
    ['androidx.car.app.category.IOT'] = 'iot',
    ['androidx.car.app.category.WEATHER'] = 'weather',
}

-- The templates that each category of CarPlay allows, as the CarPlay framework documents them for each type of app, where any other template raises an exception of the system.
Templates.kCarPlay = {
    audio = {'nowPlaying', 'search', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    video = {'nowPlaying', 'search', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    communication = {'information', 'nowPlaying', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    navigation = {'map', 'information', 'search', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    charging = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    fueling = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    parking = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    quickOrdering = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    drivingTask = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    publicSafety = {'information', 'nowPlaying', 'pointsOfInterest', 'search', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
    voiceConversation = {'information', 'pointsOfInterest', 'tabs', 'list', 'grid', 'voiceControl', 'actionSheet', 'alert'},
}

-- The templates of the Car App Library for each category of Android for Cars: the map that the app draws for navigation, points of interest and weather, and the place list on the map of the host for points of interest alone. Android has no voice control and no now playing template, since the assistant and the media apps of Media3 serve them.
Templates.kAndroid = {
    navigation = {'map', 'information', 'search', 'tabs', 'list', 'grid', 'actionSheet', 'alert'},
    pointsOfInterest = {'map', 'pointsOfInterest', 'information', 'search', 'tabs', 'list', 'grid', 'actionSheet', 'alert'},
    iot = {'information', 'search', 'tabs', 'list', 'grid', 'actionSheet', 'alert'},
    weather = {'map', 'information', 'search', 'tabs', 'list', 'grid', 'actionSheet', 'alert'},
}

-- The templates that the car shows at most at once, the root included, which CarPlay lowers for some categories, and for two of them more before iOS 26.4.
Templates.kDepths = {fueling = 3, quickOrdering = 3, drivingTask = 3, voiceConversation = 3}
Templates.kOlderDepths = {quickOrdering = 2, drivingTask = 2}
Templates.kDepth = 5

function Templates.contains(list, value)
    for _, item in ipairs(list) do
        if item == value then
            return true
        end
    end
    return false
end

-- The category of the app on the platform that runs, with the name of the system and the templates that it allows, or nil where the app names none.
function Templates.category(platform, parameters)
    if platform == 'ios' then
        local category = Templates.kCarPlayCategories[parameters.carPlayEntitlement]
        return category, 'CarPlay', category and Templates.kCarPlay[category]
    end
    if platform == 'android' then
        local category = Templates.kAndroidCategories[parameters.androidCategory]
        return category, 'Android for Cars', category and Templates.kAndroid[category]
    end
    return nil, nil, nil
end

-- The most templates that the car shows at once for a category on the version of the system, such as "26.4".
function Templates.depth(category, version)
    local major, minor = string.match(version or '', '^(%d+)%.?(%d*)')
    local number = (tonumber(major) or 0) * 100 + (tonumber(minor) or 0)
    return number < 2604 and Templates.kOlderDepths[category] or Templates.kDepths[category] or Templates.kDepth
end

-- Raises the sentence of a mistake, which the functions of the module raise again at the place of the call of the app.
function Templates.fail(message)
    error(message, 0)
end

function Templates.string(template, key, value, required)
    if value == nil and not required then
        return
    end
    if type(value) ~= 'string' or value == '' then
        Templates.fail(string.format('The field "%s" of the template "%s" is a text that is not empty.', key, tostring(template.id)))
    end
end

function Templates.image(template, key, value)
    if value ~= nil and (type(value) ~= 'string' or value == '') then
        Templates.fail(string.format('The field "%s" of the template "%s" holds the bytes of a PNG file.', key, tostring(template.id)))
    end
end

function Templates.boolean(template, key, value)
    if value ~= nil and type(value) ~= 'boolean' then
        Templates.fail(string.format('The field "%s" of the template "%s" is a boolean.', key, tostring(template.id)))
    end
end

function Templates.list(template, key, value, required)
    if value == nil and not required then
        return {}
    end
    if type(value) ~= 'table' or (required and #value == 0) then
        Templates.fail(string.format('The field "%s" of the template "%s" is a list with at least one entry.', key, tostring(template.id)))
    end
    return value
end

-- Checks the ids of a list of entries, which must be texts that are not empty and differ from each other.
function Templates.ids(template, key, entries)
    local seen = {}
    for index, entry in ipairs(entries) do
        if type(entry) ~= 'table' or type(entry.id) ~= 'string' or entry.id == '' then
            Templates.fail(string.format('Entry %d of "%s" of the template "%s" needs an "id" that is a text that is not empty.', index, key, tostring(template.id)))
        end
        if seen[entry.id] then
            Templates.fail(string.format('Two entries of "%s" of the template "%s" share the id "%s".', key, tostring(template.id), entry.id))
        end
        seen[entry.id] = true
    end
end

function Templates.actions(template, key, actions, needsTitle)
    Templates.ids(template, key, actions)
    for _, action in ipairs(actions) do
        if needsTitle or action.image == nil then
            Templates.string(template, key .. '.title', action.title, true)
        end
        Templates.image(template, key .. '.image', action.image)
        if action.style ~= nil and not Templates.kStyles[action.style] then
            Templates.fail(string.format('The action "%s" of the template "%s" has the style "%s", while a style is "default", "confirm", "cancel" or "destructive".', action.id, tostring(template.id), tostring(action.style)))
        end
    end
end

function Templates.items(template, key, items)
    Templates.ids(template, key, items)
    for _, item in ipairs(items) do
        Templates.string(template, key .. '.text', item.text, true)
        Templates.string(template, key .. '.detail', item.detail, false)
        Templates.image(template, key .. '.image', item.image)
        if item.accessory ~= nil and not Templates.kAccessories[item.accessory] then
            Templates.fail(string.format('The item "%s" of the template "%s" has the accessory "%s", while an accessory is "none" or "disclosure".', item.id, tostring(template.id), tostring(item.accessory)))
        end
        Templates.boolean(template, key .. '.playing', item.playing)
        if item.progress ~= nil and (type(item.progress) ~= 'number' or item.progress < 0 or item.progress > 1) then
            Templates.fail(string.format('The progress of the item "%s" of the template "%s" is a number from 0 to 1.', item.id, tostring(template.id)))
        end
    end
end

Templates.kCheck = {}

function Templates.kCheck.list(template)
    local sections = Templates.list(template, 'sections', template.sections, true)
    local items = {}
    for index, section in ipairs(sections) do
        if type(section) ~= 'table' then
            Templates.fail(string.format('Section %d of the template "%s" is a table.', index, template.id))
        end
        Templates.string(template, 'sections.header', section.header, false)
        for _, item in ipairs(Templates.list(template, 'sections.items', section.items, false)) do
            table.insert(items, item)
        end
    end
    Templates.items(template, 'sections.items', items)
    Templates.string(template, 'emptyText', template.emptyText, false)
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, false), false)
end

function Templates.kCheck.grid(template)
    local items = Templates.list(template, 'items', template.items, true)
    Templates.ids(template, 'items', items)
    for _, item in ipairs(items) do
        Templates.string(template, 'items.text', item.text, true)
        Templates.image(template, 'items.image', item.image)
        if item.image == nil then
            Templates.fail(string.format('The item "%s" of the grid "%s" needs an "image", which both platforms draw above its text.', item.id, template.id))
        end
    end
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, false), false)
end

function Templates.kCheck.tabs(template)
    local tabs = Templates.list(template, 'tabs', template.tabs, true)
    for index, tab in ipairs(tabs) do
        if type(tab) ~= 'table' or not Templates.kTabs[tab.type] then
            Templates.fail(string.format('Tab %d of the template "%s" is a list, a grid or an information template.', index, template.id))
        end
        Templates.string(tab, 'tabTitle', tab.tabTitle, true)
        Templates.image(tab, 'tabImage', tab.tabImage)
        if tab.tabImage == nil then
            Templates.fail(string.format('The tab "%s" of the template "%s" needs a "tabImage", which both platforms draw above its title.', tostring(tab.id), template.id))
        end
        Templates.check(tab)
    end
    Templates.ids(template, 'tabs', tabs)
    if template.selected ~= nil then
        Templates.string(template, 'selected', template.selected, true)
    end
end

function Templates.kCheck.information(template)
    local rows = Templates.list(template, 'rows', template.rows, true)
    for index, row in ipairs(rows) do
        if type(row) ~= 'table' or type(row.title) ~= 'string' or type(row.detail) ~= 'string' then
            Templates.fail(string.format('Row %d of the template "%s" is a table with the texts "title" and "detail".', index, template.id))
        end
    end
    if template.layout ~= nil and not Templates.kLayouts[template.layout] then
        Templates.fail(string.format('The layout of the template "%s" is "leading" or "twoColumns".', template.id))
    end
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, false), true)
end

function Templates.kCheck.pointsOfInterest(template)
    local places = Templates.list(template, 'places', template.places, true)
    Templates.ids(template, 'places', places)
    for _, place in ipairs(places) do
        Templates.string(template, 'places.title', place.title, true)
        Templates.string(template, 'places.subtitle', place.subtitle, false)
        Templates.string(template, 'places.summary', place.summary, false)
        Templates.string(template, 'places.detail', place.detail, false)
        if type(place.latitude) ~= 'number' or type(place.longitude) ~= 'number' then
            Templates.fail(string.format('The place "%s" of the template "%s" needs a "latitude" and a "longitude" in degrees.', place.id, template.id))
        end
        Templates.actions(template, 'places.actions', Templates.list(template, 'places.actions', place.actions, false), true)
    end
end

function Templates.kCheck.map(template)
    Templates.boolean(template, 'panning', template.panning)
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, false), false)
    local buttons = Templates.list(template, 'mapButtons', template.mapButtons, false)
    Templates.ids(template, 'mapButtons', buttons)
    for _, button in ipairs(buttons) do
        if button.image == nil then
            Templates.fail(string.format('The map button "%s" of the template "%s" needs an "image".', button.id, template.id))
        end
        Templates.image(template, 'mapButtons.image', button.image)
    end
    if template.content ~= nil then
        if type(template.content) ~= 'table' or not Templates.kTabs[template.content.type] then
            Templates.fail(string.format('The content of the map "%s" is a list, a grid or an information template.', template.id))
        end
        Templates.check(template.content)
    end
end

function Templates.kCheck.search(template)
    Templates.string(template, 'hint', template.hint, false)
    Templates.items(template, 'items', Templates.list(template, 'items', template.items, false))
end

function Templates.kCheck.voiceControl(template)
    local states = Templates.list(template, 'states', template.states, true)
    Templates.ids(template, 'states', states)
    for _, state in ipairs(states) do
        local titles = Templates.list(template, 'states.titles', state.titles, true)
        for _, title in ipairs(titles) do
            Templates.string(template, 'states.titles', title, true)
        end
        Templates.image(template, 'states.image', state.image)
        Templates.image(template, 'states.background', state.background)
        Templates.boolean(template, 'states.repeats', state.repeats)
        local buttons = Templates.list(template, 'states.actions', state.actions, false)
        Templates.ids(template, 'states.actions', buttons)
        for _, button in ipairs(buttons) do
            if button.image == nil then
                Templates.fail(string.format('The action "%s" of the state "%s" of the template "%s" needs an "image", which CarPlay shows with its title.', button.id, state.id, template.id))
            end
            Templates.image(template, 'states.actions.image', button.image)
            Templates.string(template, 'states.actions.title', button.title, false)
            Templates.boolean(template, 'states.actions.enabled', button.enabled)
        end
    end
    Templates.string(template, 'state', template.state, true)
    local actions = Templates.list(template, 'actions', template.actions, false)
    if #actions > 4 then
        Templates.fail(string.format('The voice control template "%s" has %d actions, while its bar shows at most 4.', template.id, #actions))
    end
    Templates.actions(template, 'actions', actions, false)
end

function Templates.kCheck.alert(template)
    local titles = Templates.list(template, 'titles', template.titles, true)
    for _, title in ipairs(titles) do
        Templates.string(template, 'titles', title, true)
    end
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, true), true)
end

function Templates.kCheck.actionSheet(template)
    Templates.string(template, 'message', template.message, false)
    Templates.actions(template, 'actions', Templates.list(template, 'actions', template.actions, true), true)
end

function Templates.kCheck.nowPlaying(template)
    Templates.boolean(template, 'upNext', template.upNext)
    Templates.boolean(template, 'albumArtist', template.albumArtist)
end

-- Checks one description and raises the sentence of its first mistake.
function Templates.check(template)
    if type(template) ~= 'table' then
        error('A template is a table with its "id" and its "type".', 0)
    end
    if type(template.id) ~= 'string' or template.id == '' then
        error('A template needs an "id" that is a text that is not empty.', 0)
    end
    local check = Templates.kCheck[template.type]
    if not check then
        error(string.format('The template "%s" has the type "%s", while a type is %s.', template.id, tostring(template.type), table.concat(Templates.kKinds, ', ')), 0)
    end
    Templates.string(template, 'title', template.title, false)
    check(template)
end

-- Checks that the category of the app on the platform that runs allows a template and every template inside it.
function Templates.allow(template, platform, parameters)
    local category, system, allowed = Templates.category(platform, parameters)
    if not allowed then
        return
    end
    local kinds = {template.type}
    for _, tab in ipairs(template.type == 'tabs' and template.tabs or {}) do
        table.insert(kinds, tab.type)
    end
    if template.type == 'map' and template.content then
        table.insert(kinds, template.content.type)
    end
    for _, kind in ipairs(kinds) do
        if not Templates.contains(allowed, kind) then
            error(string.format('The %s category "%s" does not allow the template "%s". It allows %s.', system, category, kind, table.concat(allowed, ', ')), 0)
        end
    end
    if template.type == 'map' then
        Templates.allowMap(template, platform, category)
    end
end

-- The map of CarPlay shows only buttons over the map that the app draws, while Android for Cars shows a list, a grid or an information beside the map, and a map without them only in the navigation template, whose bar needs an action.
function Templates.allowMap(template, platform, category)
    if platform == 'ios' and template.content then
        error(string.format('The map of CarPlay shows no content. Push the list, grid or information of the map "%s" over it with "pushAsync".', template.id), 0)
    end
    if platform ~= 'android' or template.content then
        return
    end
    if category ~= 'navigation' then
        error(string.format('The map "%s" needs a "content" in the Android for Cars category "%s", since only navigation apps show a map alone.', template.id, category), 0)
    end
    if not template.actions or #template.actions == 0 then
        error(string.format('The map "%s" needs at least one action, which the navigation template of Android for Cars shows in its bar.', template.id), 0)
    end
end

return Templates
