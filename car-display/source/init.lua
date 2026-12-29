-- Lua API of the Car Display plugin, which an app loads with `require('car-display')`. It shows the app on the car display of CarPlay, Android Auto and Android Automotive OS through the templates of each platform, which the app describes once as tables: lists, grids, tabs, information, points of interest, a map with its buttons and content, search, voice control, alerts, action sheets and the now playing screen. The category of the app on each platform decides which templates it shows. The map of a navigation app is a display of the engine, which the app opens an output on and draws into, and the module tells the app whether a car shows it and whether the car drives.
local async = require('async')
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local system = require('haylen.system')

local Templates = require('car-display.templates')

local handle = bridge.plugin('car-display')
local carDisplay = {}

-- The state of the module, which the native part reports as the module loads and at every change, and which the app reads at once.
local State = {
    connection = 'none',
    drivingState = 'unknown',
    limits = {},
}

State.kEvents = {
    connectionChanged = true,
    drivingStateChanged = true,
    limitsChanged = true,
    selected = true,
    action = true,
    tabSelected = true,
    searchChanged = true,
    searchSubmitted = true,
    popped = true,
    regionChanged = true,
    zoom = true,
}
State.kEventNames = '"connectionChanged", "drivingStateChanged", "limitsChanged", "selected", "action", "tabSelected", "searchChanged", "searchSubmitted", "popped", "regionChanged" and "zoom"'
State.kCallOptions = {owner = true, cancel = true}
State.kImages = {image = true, tabImage = true}

-- Whether the native part of the plugin runs on this platform, which iOS and Android load.
function carDisplay.supported()
    return handle.native
end

-- The category of the app on the platform that runs, such as `navigation`, which the parameter `carPlayEntitlement` names on iOS and `androidCategory` on Android, or nil.
function carDisplay.category()
    return (Templates.category(haylen.platform, handle.parameters))
end

-- The types of the templates that the category allows on this platform, such as `list` and `map`, or nil without a category.
function carDisplay.templates()
    return (select(3, Templates.category(haylen.platform, handle.parameters)))
end

-- The instrument cluster of Android shows the map of a navigation app alone, so an app of another category that asks for it names a mistake in `haylen.json`.
if haylen.platform == 'android' and handle.parameters.androidCluster and carDisplay.category() ~= 'navigation' then
    error('The parameter "androidCluster" of the plugin "car-display" shows the map of a navigation app in the instrument cluster, while "androidCategory" names another category. Set "androidCluster" to false, or "androidCategory" to "androidx.car.app.category.NAVIGATION".', 2)
end

-- The ids of the displays of the engine that show the map of a navigation app while a car shows them: the base view of the map template of CarPlay, the Dashboard of CarPlay, the instrument cluster of CarPlay and of Android, and the surface of the map templates of Android Auto and Android Automotive OS.
carDisplay.displays = {carplay = 'car-display.carplay', dashboard = 'car-display.dashboard', cluster = 'car-display.cluster', android = 'car-display.android'}

-- The most templates that the car shows at once for the category of the app.
function State.depth()
    return Templates.depth(carDisplay.category(), system.info().osVersion)
end

function State.options(options)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of a call of the plugin "car-display" are a table, not a %s.', type(options)), 3)
    end
    for key in pairs(options) do
        if not State.kCallOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

-- Copies a description for the bridge, with the PNG files of its images marked as bytes.
function State.payload(value)
    if type(value) ~= 'table' then
        return value
    end
    local copy = {}
    for key, item in pairs(value) do
        if State.kImages[key] and type(item) == 'string' then
            copy[key] = bridge.bytes(item)
        else
            copy[key] = State.payload(item)
        end
    end
    return copy
end

-- Checks a template and the category of the app, and raises the sentence of the first mistake at the call of the app.
function State.check(template)
    local checked, message = pcall(Templates.check, template)
    if checked then
        checked, message = pcall(Templates.allow, template, haylen.platform, handle.parameters)
    end
    if not checked then
        error(message, 3)
    end
end

-- A promise that rejects at once with the code `unsupported`, which reaches the error screen only when the app does not await it.
function State.unsupported(message)
    return async.promise(function()
        error({code = 'unsupported', message = message}, 0)
    end)
end

function State.call(method, payload, options)
    if not carDisplay.supported() then
        return State.unsupported('This platform has no car display, so the plugin "car-display" shows nothing here.')
    end
    if not carDisplay.category() then
        local parameter = haylen.platform == 'ios' and 'carPlayEntitlement' or 'androidCategory'
        return State.unsupported(string.format('The app shows nothing in the car, since the parameter "%s" of the plugin "car-display" names no category.', parameter))
    end
    return handle:callAsync(method, payload, {owner = options.owner, cancel = options.cancel})
end

function State.apply(report)
    State.connection = report.connection or State.connection
    State.drivingState = report.drivingState or State.drivingState
    State.limits = report.limits or State.limits
end

-- Whether a car shows the app now: `none`, `projection` when a phone shows it on the car display, as CarPlay and Android Auto do, or `native` when the car runs it, as Android Automotive OS does.
function carDisplay.connection()
    return State.connection
end

-- Whether the car drives: `parked`, `moving`, or `unknown` where the system does not tell, which is CarPlay, Android Auto and every place without a car. Android Automotive OS tells it through its restrictions of the user experience, which a game or a video that only plays while parked follows.
function carDisplay.drivingState()
    return State.drivingState
end

-- What the car limits now: `listItems` and `gridItems`, the items that a list and a grid show at most, which Android tells once a car connected, `depth`, the templates that the car shows at once, and on CarPlay `scale`, the scale of its images, with `keyboard` and `lists`, which are true while the car limits the keyboard and the length of the lists, as it does while it drives.
function carDisplay.limits()
    local copy = {}
    for key, value in pairs(State.limits) do
        copy[key] = value
    end
    copy.depth = State.depth()
    return copy
end

-- Replaces every template that the car shows with `template`, which the car shows at once and every time it connects again. Answers `{connection}`.
function carDisplay.setRootAsync(template, options)
    State.check(template)
    options = State.options(options)
    if Templates.kModal[template.type] then
        error(string.format('The template "%s" of the type "%s" shows over the others with "presentAsync".', template.id, template.type), 2)
    end
    return State.call('setRoot', {template = State.payload(template), depth = State.depth()}, options)
end

-- Shows `template` over the templates that the car shows, as long as the category allows one more. Tabs show only as the root, since CarPlay adds them to no other templates. Answers `{connection}`.
function carDisplay.pushAsync(template, options)
    State.check(template)
    options = State.options(options)
    if Templates.kModal[template.type] then
        error(string.format('The template "%s" of the type "%s" shows over the others with "presentAsync".', template.id, template.type), 2)
    end
    if template.type == 'tabs' then
        error(string.format('The template "%s" of the type "tabs" shows with "setRootAsync", since the car shows tabs only as the root.', template.id), 2)
    end
    return State.call('push', {template = State.payload(template), depth = State.depth()}, options)
end

-- Replaces the template of the same id, wherever it shows, with `template`, such as the new results of a search or the item that plays. Answers `{connection}`.
function carDisplay.updateAsync(template, options)
    State.check(template)
    options = State.options(options)
    return State.call('update', {template = State.payload(template)}, options)
end

-- Takes the template on top away, as the back button of the car does. Answers `{connection}`.
function carDisplay.popAsync(options)
    return State.call('pop', {}, State.options(options))
end

-- Takes every template but the root away. Answers `{connection}`.
function carDisplay.popToRootAsync(options)
    return State.call('popToRoot', {}, State.options(options))
end

-- Shows an alert, an action sheet or the voice control template over every template until the person picks an action or the app dismisses it. Answers `{connection}`.
function carDisplay.presentAsync(template, options)
    State.check(template)
    options = State.options(options)
    if not Templates.kModal[template.type] then
        error(string.format('The template "%s" of the type "%s" shows with "setRootAsync" or "pushAsync", while "presentAsync" shows an alert, an action sheet or the voice control template.', template.id, template.type), 2)
    end
    return State.call('present', {template = State.payload(template)}, options)
end

-- Dismisses the template that `presentAsync` shows. Answers `{connection}`.
function carDisplay.dismissAsync(options)
    return State.call('dismiss', {}, State.options(options))
end

-- Checks the shortcuts of the Dashboard of CarPlay and the texts of its instrument cluster.
function State.checkDashboard(dashboard)
    if type(dashboard) ~= 'table' then
        error('The Dashboard is a table with its "buttons" and its "clusterText".', 3)
    end
    local buttons = dashboard.buttons or {}
    local checked, message = pcall(function()
        Templates.ids({id = 'dashboard'}, 'buttons', buttons)
        for _, button in ipairs(buttons) do
            local titles = Templates.list({id = 'dashboard'}, 'buttons.titles', button.titles, true)
            for _, title in ipairs(titles) do
                Templates.string({id = 'dashboard'}, 'buttons.titles', title, true)
            end
            Templates.string({id = 'dashboard'}, 'buttons.link', button.link, false)
            Templates.image({id = 'dashboard'}, 'buttons.image', button.image)
        end
        for _, text in ipairs(Templates.list({id = 'dashboard'}, 'clusterText', dashboard.clusterText, false)) do
            Templates.string({id = 'dashboard'}, 'clusterText', text, true)
        end
    end)
    if not checked then
        error(message, 3)
    end
end

-- Sets the shortcuts that the Dashboard of CarPlay shows beside the map of a navigation app while no guidance drives, at most two, each of which sends the event `action` and opens its `link` on the car display, and the texts that the instrument cluster shows then, from the longest to the shortest. CarPlay shows the map in the Dashboard only while the app offers shortcuts there, and Android for Cars has no Dashboard, so the call fails with the code `unsupported` there. Answers `{connection}`.
function carDisplay.setDashboardAsync(dashboard, options)
    State.checkDashboard(dashboard)
    options = State.options(options)
    if haylen.platform ~= 'ios' then
        return State.unsupported('Only CarPlay has a Dashboard, whose shortcuts and texts this call sets.')
    end
    return State.call('setDashboard', State.payload({buttons = dashboard.buttons or {}, clusterText = dashboard.clusterText or {}}), options)
end

-- Calls `listener` with the payload of each event of the car, as the README lists, and returns a `Connection` that ends with `owner`.
function carDisplay.on(event, listener, options)
    if not State.kEvents[event] then
        error(string.format('The plugin "car-display" has no event "%s". Its events are %s.', tostring(event), State.kEventNames), 2)
    end
    if type(listener) ~= 'function' then
        error('The listener of an event of the plugin "car-display" is a function.', 2)
    end
    options = options or {}
    for key in pairs(options) do
        if key ~= 'owner' then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    return handle:on(event, listener, {owner = options.owner})
end

-- The module keeps the state that the native part reports, before the listeners of the app hear the change.
if carDisplay.supported() then
    handle:on('connectionChanged', State.apply)
    handle:on('drivingStateChanged', State.apply)
    handle:on('limitsChanged', State.apply)
    haylen.spawn(function()
        local report = handle:callAsync('attach'):await()
        if report then
            State.apply(report)
        end
    end)
end

return carDisplay
