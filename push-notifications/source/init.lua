-- Lua API of the Push Notifications plugin, which an app loads with `require('push-notifications')`. The native part of each platform subscribes the device to the push service of its system and sends the messages of the server of the app as the events `received` and `opened`. The plugin `local-notifications` owns the permission `notifications`, which the app asks for with `localNotifications.requestPermissionAsync()`.
local async = require('async')
local bridge = require('haylen.bridge')
local events = require('haylen.events')
local haylen = require('haylen')

local handle = bridge.plugin('push-notifications')
local pushNotifications = {}

-- Whether the native part runs on this platform.
pushNotifications.available = handle.native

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

-- Subscribes the device to the push service of its system and returns a promise whose `await` gives the subscription, `{service, token}` with the fields of its service, which the app sends to its server. The device stays subscribed until `unsubscribe`, also over the next starts of the app. The table `options` takes the `owner`, the `cancel` and the `timeout` of a bridge call.
function pushNotifications.subscribe(options)
    return call('subscribe', options)
end

-- Ends the subscription, so messages to its token no longer arrive. Returns a promise whose `await` gives `{}`.
function pushNotifications.unsubscribe(options)
    return call('unsubscribe', options)
end

-- Calls `listener(subscription)` with the subscription that `subscribe` gives, after each `subscribe`, at every start of the app while the device is subscribed, and when the service changes the token. The event is retained. Returns the connection that stops it.
function pushNotifications.onSubscribed(listener, options)
    return handle:on('subscribed', listener, options)
end

-- Calls `listener({title, body, data, silent})` for a message that arrives while the app is in front and for a silent message, which shows nothing. The event is retained. Returns the connection that stops it.
function pushNotifications.onReceived(listener, options)
    return handle:on('received', listener, options)
end

-- Calls `listener({title, body, data, silent})` when the person taps the notification of a message. The event is retained, so the tap that launched the app reaches the first listener. Returns the connection that stops it.
function pushNotifications.onOpened(listener, options)
    return handle:on('opened', listener, options)
end

-- The engine part of Windows takes the settings of the app as it loads. The tap on a notification there opens a link of the app, which holds the message, and the engine part turns it into the event `opened`.
if haylen.platform == 'windows' and handle.native then
    handle:send('configure', {showInForeground = handle.parameters.showInForeground})
    events.on('linkOpened', function(event)
        handle:send('open', {url = event.url})
    end)
end

return pushNotifications
