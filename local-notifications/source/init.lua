-- Lua API of the Local Notifications plugin, which an app loads with `require('local-notifications')`. The native part of each platform schedules, lists and cancels the notifications of the app, and sends the tap on one of them as the event `opened`. The plugin owns the permission `notifications`, which the app checks and asks for with `localNotifications.permissionAsync()` and `localNotifications.requestPermissionAsync()` through the System Permissions plugin.
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local system = require('haylen.system')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('local-notifications')
local localNotifications = {}

local kEvents = {opened = true}

local permission = systemPermissions.declare('local-notifications', {'notifications'})

-- Linux keeps no notification that waits, so the engine part of `engine/` only shows them, and `localNotifications.linux` serves the Lua API and waits for them with the event loop of the app. The engine part belongs to the process, while the state of `localNotifications.linux` belongs to the app, so every app that the process runs makes it again.
local linux = nil
if system.info().os == 'linux' then
    linux = require('local-notifications.linux').new(handle)
end

-- Windows keeps the toasts that wait, so the engine part of `engine/` answers every method, and shows the toasts under the identifier of the app, which the shortcut of its installer carries.
if haylen.platform == 'windows' then
    handle:send('configure', {identifier = haylen.config.identifier})
end

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function localNotifications.supported()
    return handle.native
end

-- Returns a promise whose `await` gives the state of the permission `notifications`, without asking the person, or `nil`, the message and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
localNotifications.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `notifications` that the person left, after the prompt of the system while the state is `prompt`, or `nil`, the message and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
localNotifications.requestPermissionAsync = permission.requestAsync

local kScheduleKeys = {id = true, title = true, body = true, seconds = true, date = true, sound = true, badge = true, data = true}

local function scheduleParams(options)
    if type(options) ~= 'table' then
        error('The function "localNotifications.scheduleAsync" takes a table of options.', 3)
    end
    for key in pairs(options) do
        if not kScheduleKeys[key] then
            error(string.format('Unknown option "%s".', tostring(key)), 3)
        end
    end

    if type(options.id) ~= 'string' or options.id == '' then
        error('A notification needs an "id" that is a string with at least one character.', 3)
    end
    if type(options.title) ~= 'string' then
        error(string.format('The notification "%s" needs a "title" that is a string.', options.id), 3)
    end
    if options.body ~= nil and type(options.body) ~= 'string' then
        error(string.format('The "body" of the notification "%s" is a string.', options.id), 3)
    end
    if options.sound ~= nil and type(options.sound) ~= 'boolean' then
        error(string.format('The "sound" of the notification "%s" is a boolean.', options.id), 3)
    end
    if options.badge ~= nil and (math.type(options.badge) ~= 'integer' or options.badge < 0) then
        error(string.format('The "badge" of the notification "%s" is an integer of 0 or more.', options.id), 3)
    end

    -- The notification comes after a number of seconds or at a moment, given as a Unix time in seconds such as the one of `os.time()`.
    if (options.seconds == nil) == (options.date == nil) then
        error(string.format('The notification "%s" needs either "seconds" or "date".', options.id), 3)
    end
    if options.seconds ~= nil and (type(options.seconds) ~= 'number' or options.seconds <= 0) then
        error(string.format('The "seconds" of the notification "%s" are a number above 0.', options.id), 3)
    end
    if options.date ~= nil and (type(options.date) ~= 'number' or options.date <= os.time()) then
        error(string.format('The "date" of the notification "%s" is a Unix time in seconds that has not passed yet.', options.id), 3)
    end

    return {id = options.id, title = options.title, body = options.body or '', seconds = options.seconds, date = options.date, sound = options.sound ~= false, badge = options.badge, data = options.data}
end

local function checkId(id, name)
    if type(id) ~= 'string' or id == '' then
        error(string.format('The function "localNotifications.%s" takes the id of a notification, a string with at least one character.', name), 3)
    end
end

-- Schedules a notification, which replaces a notification of the app with the same id. Returns a promise whose `await` gives `{id, date}`, with the Unix time in seconds when the notification shows.
function localNotifications.scheduleAsync(options)
    local params = scheduleParams(options)
    if linux then
        return linux.schedule(params)
    end
    return handle:callAsync('schedule', params)
end

-- Cancels the notification `id`, whether it still waits or the system already shows it. Returns a promise whose `await` gives `{}`.
function localNotifications.cancelAsync(id)
    checkId(id, 'cancelAsync')
    if linux then
        return linux.cancel(id)
    end
    return handle:callAsync('cancel', {id = id})
end

-- Cancels every notification of the app, those that wait and those the system shows. Returns a promise whose `await` gives `{}`.
function localNotifications.cancelAllAsync()
    if linux then
        return linux.cancelAll()
    end
    return handle:callAsync('cancelAll', {})
end

-- Returns a promise whose `await` gives the list of the notifications that wait, each `{id, title, body, date, data}`, in the order of their dates.
function localNotifications.pendingAsync()
    if linux then
        return linux.pending()
    end
    return handle:callAsync('pending', {})
end

-- Returns a promise whose `await` gives the list of the notifications that the system shows, each `{id, title, body, date, data}` with the date when it showed, in the order of their dates.
function localNotifications.deliveredAsync()
    if linux then
        return linux.delivered()
    end
    return handle:callAsync('delivered', {})
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function localNotifications.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "local-notifications" has no event "%s". Its only event is "opened".', tostring(event)), 2)
    end
    if linux then
        return linux.onOpened(listener, options)
    end
    return handle:on(event, listener, options)
end

return localNotifications
