-- Lua API of the Firebase plugin, which an app loads with `require('firebase')`. The native part of iOS, Android and the web configures the default Firebase app before any Lua runs, and the plugins `firebase-analytics`, `firebase-messaging` and `firebase-crashlytics` use it.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('firebase')
local firebase = {}

-- Whether the native part runs on this platform: iOS, Android and the web.
function firebase.supported()
    return handle.native
end

-- Returns a promise whose `await` gives the default Firebase app as `{name, projectId, appId, senderId, dataCollection}`, or fails with the code `notConfigured` when the configuration of the platform is missing or invalid.
function firebase.appAsync()
    return handle:callAsync('app')
end

-- Turns the automatic data collection of every Firebase library on or off, which the app keeps off until the person agrees to it where the law asks for consent. Returns a promise whose `await` gives `{enabled}`.
function firebase.setDataCollectionAsync(enabled)
    if type(enabled) ~= 'boolean' then
        error('The function "firebase.setDataCollectionAsync" takes a boolean.', 2)
    end
    return handle:callAsync('setDataCollection', {enabled = enabled})
end

return firebase
