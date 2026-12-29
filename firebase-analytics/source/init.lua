-- Lua API of the Firebase Analytics plugin, which an app loads with `require('firebase-analytics')`. It needs the plugin `firebase`, which configures the Firebase app it logs into.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('firebase-analytics')
local analytics = {}

local kConsentKeys = {analyticsStorage = true, adStorage = true, adUserData = true, adPersonalization = true}

-- Whether the native part runs on this platform: iOS, Android and the web.
function analytics.supported()
    return handle.native
end

-- Logs an event with an optional table of parameters, whose values are texts, numbers, flags or lists of item tables, such as `analytics.logEventAsync('level_up', {level = 3})`. Returns a promise.
function analytics.logEventAsync(name, params)
    if type(name) ~= 'string' or name == '' then
        error('The function "analytics.logEventAsync" takes the name of the event as a string with at least one character.', 2)
    end
    if params ~= nil and type(params) ~= 'table' then
        error('The parameters of the event "' .. name .. '" are a table.', 2)
    end
    return handle:callAsync('logEvent', {name = name, params = params})
end

-- Names the user of the events that follow, or clears the name with `nil`.
function analytics.setUserIdAsync(id)
    if id ~= nil and type(id) ~= 'string' then
        error('The function "analytics.setUserIdAsync" takes a string or nil.', 2)
    end
    return handle:callAsync('setUserId', {id = id})
end

-- Sets a user property to a text, or clears it with `nil`.
function analytics.setUserPropertyAsync(name, value)
    if type(name) ~= 'string' or name == '' then
        error('The function "analytics.setUserPropertyAsync" takes the name of the property as a string with at least one character.', 2)
    end
    if value ~= nil and type(value) ~= 'string' then
        error('The value of the user property "' .. name .. '" is a string or nil.', 2)
    end
    return handle:callAsync('setUserProperty', {name = name, value = value})
end

-- Sets the consent of the person, a table whose keys `analyticsStorage`, `adStorage`, `adUserData` and `adPersonalization` take `'granted'` or `'denied'`.
function analytics.setConsentAsync(consent)
    if type(consent) ~= 'table' then
        error('The function "analytics.setConsentAsync" takes a table of consents.', 2)
    end
    for key, value in pairs(consent) do
        if not kConsentKeys[key] then
            error(string.format('Unknown option "%s".', tostring(key)), 2)
        end
        if value ~= 'granted' and value ~= 'denied' then
            error(string.format('The consent "%s" takes "granted" or "denied".', key), 2)
        end
    end
    return handle:callAsync('setConsent', consent)
end

-- Turns the collection of Analytics on or off for this device. Returns a promise whose `await` gives `{enabled}`.
function analytics.setCollectionEnabledAsync(enabled)
    if type(enabled) ~= 'boolean' then
        error('The function "analytics.setCollectionEnabledAsync" takes a boolean.', 2)
    end
    return handle:callAsync('setCollectionEnabled', {enabled = enabled})
end

-- Returns a promise whose `await` gives `{id}`, the app instance ID of Analytics, or the client ID of Google Analytics on the web. The table `options` takes the `owner`, `cancel` and `timeout` of a bridge call, which give the call up.
function analytics.appInstanceIdAsync(options)
    return handle:callAsync('appInstanceId', {}, options)
end

-- Clears the data that Analytics keeps on the device and starts a new app instance. Returns a promise whose `await` gives `{reset}`. The web fails it with the code `unsupported`.
function analytics.resetAnalyticsDataAsync()
    return handle:callAsync('resetAnalyticsData')
end

return analytics
