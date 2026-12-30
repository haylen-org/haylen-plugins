-- Lua API of the Firebase Cloud Messaging plugin, which an app loads with `require('firebase-messaging')`. It needs the plugins `firebase` and `local-notifications`, whose permission `notifications` the app asks for with `localNotifications.requestPermissionAsync()` of the plugin `local-notifications` before notifications show. Messages reach the event `messageReceived` while the app runs, taps on notifications reach the event `messageOpened`, also the tap that launched the app, and every registration of the app instance reaches the listeners of the event `deviceAdded`.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('firebase-messaging')
local messaging = {}

local kEvents = {deviceAdded = true, deviceFailed = true, messageOpened = true, messageReceived = true}

-- Whether the native part runs on this platform: iOS, Android and the web.
function messaging.supported()
    return handle.native
end

local function checkTopic(name, topic)
    if type(topic) ~= 'string' or topic == '' then
        error(string.format('The function "messaging.%s" takes the name of the topic as a string with at least one character.', name), 3)
    end
end

-- Registers the app instance with Cloud Messaging and returns a promise whose `await` gives `{installationId}`, the Firebase installation ID that the server of the app sends messages to. It fails with the code `unavailable` while Firebase cannot register, such as on a device without the services of Google, and on the web with the code `denied` until the person allows notifications.
function messaging.addDeviceAsync()
    return handle:callAsync('addDevice')
end

-- Unregisters the app instance, so messages to its installation ID no longer arrive. Returns a promise whose `await` gives `{installationId}`.
function messaging.removeDeviceAsync()
    return handle:callAsync('removeDevice')
end

-- Subscribes the device to a topic. Returns a promise whose `await` gives `{topic}`. The web fails it with the code `unsupported`, since its subscriptions go through the server of the app.
function messaging.subscribeAsync(topic)
    checkTopic('subscribeAsync', topic)
    return handle:callAsync('subscribe', {topic = topic})
end

-- Unsubscribes the device from a topic, like `subscribeAsync`.
function messaging.unsubscribeAsync(topic)
    checkTopic('unsubscribeAsync', topic)
    return handle:callAsync('unsubscribe', {topic = topic})
end

-- Turns on or off the registration that Firebase makes on its own when the app starts. Returns a promise whose `await` gives `{enabled}`. The web fails it with the code `unsupported`, since the web registers only when the app asks.
function messaging.setAutoInitEnabledAsync(enabled)
    if type(enabled) ~= 'boolean' then
        error('The function "messaging.setAutoInitEnabledAsync" takes a boolean.', 2)
    end
    return handle:callAsync('setAutoInitEnabled', {enabled = enabled})
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function messaging.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "firebase-messaging" has no event "%s". Its events are "deviceAdded", "deviceFailed", "messageOpened" and "messageReceived".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return messaging
