-- Lua API of the Watch Companion plugin, which an app loads with `require('watch-companion')`. The plugin brings a watch app with the app of the phone, a SwiftUI app on the Apple Watch and a Compose app on Wear OS, which runs without the engine. The app describes the screens of the watch as tables, lists of texts, buttons, toggles, gauges, images and links to other screens, which the watch keeps for when the phone is away, and a summary that the complications of watchOS and the tile and complications of Wear OS show. The buttons and toggles that the person uses on the watch reach the app as the event `action`, which wakes the app of the phone without a window when it does not run, and the text that the app answers shows on the watch.
local assets = require('haylen.assets')
local async = require('async')
local bridge = require('haylen.bridge')

local Screens = require('watch-companion.screens')

local handle = bridge.plugin('watch-companion')
local watch = {}

local Module = {}

Module.kCallOptions = {owner = true, cancel = true, timeout = true}
Module.kListenOptions = {owner = true}
Module.kEvents = {answerFailed = true, stateChanged = true}
Module.kUnsupported = 'Only an iPhone and an Android phone pair with a watch that runs the watch app of the plugin "watch-companion".'

-- Checks the options of a function, which take only the keys that `known` names.
function Module.options(options, name, known)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

-- Runs a check of `Screens` and raises the sentence of its first mistake at the call of the app, two levels above.
function Module.checked(check, value)
    local results = table.pack(pcall(check, value))
    if not results[1] then
        error(results[2], 3)
    end
    return table.unpack(results, 2, results.n)
end

-- Calls a method of the native part, or rejects with the code `unsupported` on a platform that pairs with no watch, which reaches the error screen only when the app does not await it.
function Module.call(method, payload, options)
    if not handle.native then
        return async.promise(function()
            error({code = 'unsupported', message = Module.kUnsupported}, 0)
        end)
    end
    return handle:callAsync(method, payload, options)
end

-- Reads the images that the screens name from the package, once each, as bytes that cross the bridge next to the screens.
function Module.images(paths)
    local images = {}
    for path in pairs(paths) do
        images[path] = bridge.bytes(assets.bytes(path))
    end
    return images
end

-- Whether the native part of the plugin runs on this platform, which iPhones and Android phones load.
function watch.supported()
    return handle.native
end

-- Resolves with the state of the watch, `{supported, paired, installed, reachable, complicationTransfers}`: whether the phone pairs with watches at all, whether a watch pairs with it, whether the watch app is installed on it, whether the watch takes a message now and, on iPhones, how many updates of the complications that wake the watch app remain today. A platform without the native part resolves with every field `false`.
function watch.stateAsync(options)
    options = Module.options(options, 'stateAsync', Module.kCallOptions)
    if not handle.native then
        return async.promise(function()
            return {supported = false, paired = false, installed = false, reachable = false}
        end)
    end
    return handle:callAsync('state', {}, options)
end

-- Sends the screens of the watch, a list whose first screen is the one the watch app opens with, each `{id, title, items}`. The watch keeps the last screens it got, so it shows them while the phone is away, and the call resolves with `true` once the system took them. It rejects with the code `unavailable` while no watch with the watch app pairs with the phone, and with `failed` and the reason of the system when the system refuses them, such as screens with images too large to send.
function watch.setScreensAsync(screens, options)
    options = Module.options(options, 'setScreensAsync', Module.kCallOptions)
    local tree, paths = Module.checked(Screens.check, screens)
    return Module.call('setScreens', {screens = tree, images = Module.images(paths)}, options)
end

-- Sends the summary that the complications of the watch face and the tile of Wear OS show, `{title, text, value, min, max}`, where `value` from `min` to `max` fills the gauge of the complications that show one. It resolves with `true` once the system took it, and rejects as `watch.setScreensAsync` does.
function watch.setSummaryAsync(summary, options)
    options = Module.options(options, 'setSummaryAsync', Module.kCallOptions)
    local checked = Module.checked(Screens.checkSummary, summary)
    return Module.call('setSummary', checked, options)
end

-- Calls `handler(action)` for every button and toggle that the person uses on the watch, until `options.owner` ends, with `{id, screen, item, kind, on, queued}`: the screen and the item of the action, its kind, `button` or `toggle`, the new state of a toggle and whether the action waited on the watch while the phone was away. The text that the handler returns shows on the watch, and an action that woke the app waits for the first handler. An action that the handler leaves unanswered for 20 seconds shows a sentence that says so on the watch.
function watch.onAction(handler, options)
    options = Module.options(options, 'onAction', Module.kListenOptions)
    return handle:on('action', function(action)
        local text = handler(action)
        if text ~= nil and type(text) ~= 'string' then
            error(string.format('The handler of "onAction" returns a text or nil, not a %s.', type(text)), 0)
        end
        handle:send('reply', {id = action.id, text = text})
    end, options)
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it: `stateChanged` with the state of `watch.stateAsync` whenever a watch pairs, the watch app installs or leaves, or the watch comes in or out of reach, and `answerFailed` with `{id, message}` when the answer to an action did not reach the watch, such as a watch that left the reach of the phone meanwhile. An action, which waits for an answer, reaches `watch.onAction` alone.
function watch.on(event, listener, options)
    if not Module.kEvents[event] then
        error(string.format('The plugin "watch-companion" has no event "%s". Its events are "answerFailed" and "stateChanged".', tostring(event)), 2)
    end
    options = Module.options(options, 'on', Module.kListenOptions)
    return handle:on(event, listener, options)
end

return watch
