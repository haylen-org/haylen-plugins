-- Lua API of the Firebase Crashlytics plugin, which an app loads with `require('firebase-crashlytics')`. It needs the plugin `firebase`. Crashes reach Crashlytics on their own, and so does every Lua error that stops the app unless the parameter `reportLuaErrors` is false.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('firebase-crashlytics')
local crashlytics = {}

-- Whether the native part runs on this platform: iOS and Android.
function crashlytics.supported()
    return handle.native
end

-- Adds a line to the log that the next report carries.
function crashlytics.logAsync(message)
    if type(message) ~= 'string' then
        error('The function "crashlytics.logAsync" takes a string.', 2)
    end
    return handle:callAsync('log', {message = message})
end

-- Names the user of the next reports, or clears the name with `nil`.
function crashlytics.setUserIdAsync(id)
    if id ~= nil and type(id) ~= 'string' then
        error('The function "crashlytics.setUserIdAsync" takes a string or nil.', 2)
    end
    return handle:callAsync('setUserId', {id = id})
end

-- Sets custom keys of the next reports from a table of texts, numbers and flags, such as `{level = 3, mode = 'hard'}`.
function crashlytics.setCustomKeysAsync(keys)
    if type(keys) ~= 'table' then
        error('The function "crashlytics.setCustomKeysAsync" takes a table of keys and values.', 2)
    end
    for key, value in pairs(keys) do
        local kind = type(value)
        if type(key) ~= 'string' or (kind ~= 'string' and kind ~= 'number' and kind ~= 'boolean') then
            error(string.format('The custom key "%s" takes a string, a number or a boolean.', tostring(key)), 2)
        end
    end
    return handle:callAsync('setCustomKeys', keys)
end

-- Records a non-fatal error with its message and, optionally, the frames of its stack, a list of `{source, line, function}` tables from the innermost call outward.
function crashlytics.recordErrorAsync(message, frames)
    if type(message) ~= 'string' then
        error('The function "crashlytics.recordErrorAsync" takes the message of the error as a string.', 2)
    end
    if frames ~= nil and type(frames) ~= 'table' then
        error('The frames of the error are a list of {source, line, function} tables.', 2)
    end
    for index, frame in ipairs(frames or {}) do
        if type(frame) ~= 'table' or type(frame.source) ~= 'string' or math.type(frame.line) ~= 'integer' then
            error(string.format('The frame %d of the error needs a "source" string and a "line" integer.', index), 2)
        end
    end
    return handle:callAsync('recordError', {message = message, frames = frames})
end

-- Turns the reports of this device on or off. Returns a promise whose `await` gives `{enabled}`.
function crashlytics.setCollectionEnabledAsync(enabled)
    if type(enabled) ~= 'boolean' then
        error('The function "crashlytics.setCollectionEnabledAsync" takes a boolean.', 2)
    end
    return handle:callAsync('setCollectionEnabled', {enabled = enabled})
end

-- Returns a promise whose `await` gives `{crashed}`, whether the previous run of the app crashed.
function crashlytics.didCrashOnPreviousExecutionAsync()
    return handle:callAsync('didCrashOnPreviousExecution')
end

-- Sends the reports that wait while the collection is off. Returns a promise whose `await` gives `{sent}`.
function crashlytics.sendUnsentReportsAsync()
    return handle:callAsync('sendUnsentReports')
end

-- Deletes the reports that wait while the collection is off. Returns a promise whose `await` gives `{deleted}`.
function crashlytics.deleteUnsentReportsAsync()
    return handle:callAsync('deleteUnsentReports')
end

-- Crashes the app half a second after the answer, so a project checks that its crashes reach Crashlytics.
function crashlytics.crashAsync()
    return handle:callAsync('crash')
end

return crashlytics
