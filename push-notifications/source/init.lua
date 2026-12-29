-- Lua API of the Push Notifications plugin, which an app loads with `require('push-notifications')`. The native part of each platform subscribes the device to the push service of its system and sends the messages of the server of the app as the events `received` and `opened`. The plugin `local-notifications` owns the permission `notifications`, which the app asks for with `localNotifications.requestPermissionAsync()`.
local async = require('async')
local bridge = require('haylen.bridge')
local events = require('haylen.events')
local haylen = require('haylen')

local handle = bridge.plugin('push-notifications')
local pushNotifications = {}

local kEvents = {opened = true, received = true, subscribed = true}

-- Whether the native part runs on this platform.
function pushNotifications.supported()
    return handle.native
end

-- Why a platform without the native part receives no push notifications.
local kReasons = {
    linux = 'Linux has no push service of the system, so the app receives messages only over a connection of its own while it runs.',
    macos = 'The desktop player has no app bundle, and the Apple Push Notification service serves only an app with one. Run the app with "haylen app run --target macos".',
}

-- Returns the call of a method, or a promise that fails with the code `unsupported` and the reason on a platform without the native part.
local function call(method, options)
    if handle.native then
        return handle:callAsync(method, {}, options)
    end
    local reason = kReasons[haylen.platform] or string.format('The plugin "push-notifications" has no native part on "%s".', haylen.platform)
    return async.promise(function()
        error({code = 'unsupported', message = reason})
    end)
end

-- Subscribes the device to the push service of its system and returns a promise whose `await` gives the subscription, `{service, token}` with the fields of its service, which the app sends to its server. The device stays subscribed until `unsubscribeAsync`, also over the next starts of the app. The table `options` takes the `owner`, the `cancel` and the `timeout` of a bridge call.
function pushNotifications.subscribeAsync(options)
    return call('subscribe', options)
end

-- Ends the subscription, so messages to its token no longer arrive. Returns a promise whose `await` gives `{}`.
function pushNotifications.unsubscribeAsync(options)
    return call('unsubscribe', options)
end

-- The engine part of Windows takes the settings of the app as it loads. The tap on a notification there opens a link of the app, which holds the message, and the engine part turns it into the event `opened`.
if haylen.platform == 'windows' and handle.native then
    handle:send('configure', {showInForeground = handle.parameters.showInForeground})
    events.on('linkOpened', function(event)
        handle:send('open', {url = event.url})
    end)
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function pushNotifications.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "push-notifications" has no event "%s". Its events are "opened", "received" and "subscribed".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return pushNotifications
