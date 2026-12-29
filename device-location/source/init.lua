-- Lua API of the Device Location plugin, which an app loads with `require('device-location')`. The native part of each platform reads the location of the device and answers the permissions `location`, `preciseLocation` and `backgroundLocation`, which the plugin declares to the System Permissions plugin.
local async = require('async')
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('device-location')
local deviceLocation = {}

local kEvents = {changed = true, stopped = true}

local permission = systemPermissions.declare('device-location', {'location', 'preciseLocation', 'backgroundLocation'})

local kDefaultTimeout = 30

-- GeoClue of Linux asks the person in the name of the desktop entry of the app, which the Linux project names after the identifier of the app.
local kDesktopId = haylen.platform == 'linux' and haylen.config.identifier or nil

-- Resolves the wait of the task that ties the running updates to their owner.
local releaseOwner = nil

local function release()
    local resolve = releaseOwner
    releaseOwner = nil

    if resolve then
        resolve()
    end
end

-- Runs a task that the owner holds, whose end stops the updates: the owner ends the task, which closes its guard, while a stop or another watch resolves its wait first.
local function tie(owner)
    release()
    if owner == nil then
        return
    end

    local released, resolve = async.deferred()
    releaseOwner = resolve
    haylen.spawn(function()
        local guard <close> = setmetatable({}, {__close = function()
            if releaseOwner == resolve then
                releaseOwner = nil
                handle:send('stop')
            end
        end})
        released:await()
    end, {owner = owner})
end

local function checkOptions(options, allowed, name)
    if type(options) ~= 'table' then
        error('The options of "' .. name .. '" are a table.', 3)
    end

    for key in pairs(options) do
        if not allowed[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end

    if options.precise ~= nil and type(options.precise) ~= 'boolean' then
        error('The option "precise" of "' .. name .. '" is a boolean.', 3)
    end
end

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function deviceLocation.supported()
    return handle.native
end

-- Asks for one fix of the location, precise when `options.precise` is true, which fails with the code `timeout` once `options.timeout` seconds pass without one, 30 by default. Returns a promise whose `await` gives a place, `{latitude, longitude, accuracy, altitude, speed, heading, timestamp}`.
function deviceLocation.currentAsync(options)
    options = options or {}
    checkOptions(options, {precise = true, timeout = true}, 'deviceLocation.currentAsync')

    local timeout = options.timeout or kDefaultTimeout
    if type(timeout) ~= 'number' or timeout <= 0 then
        error('The option "timeout" of "deviceLocation.currentAsync" is a positive number of seconds.', 2)
    end

    return handle:callAsync('current', {precise = options.precise == true, timeout = timeout, desktopId = kDesktopId})
end

-- Starts the updates of the location, which reach the listeners of the event `changed` once the device moved `options.distance` meters, 0 by default, precise when `options.precise` is true and also while the app is in the background when `options.background` is true. The table `options` takes `owner`, whose end stops the updates. Returns a promise that resolves once the updates run.
function deviceLocation.watchAsync(options)
    options = options or {}
    checkOptions(options, {distance = true, precise = true, background = true, owner = true}, 'deviceLocation.watchAsync')

    local distance = options.distance or 0
    if type(distance) ~= 'number' or distance < 0 then
        error('The option "distance" of "deviceLocation.watchAsync" is a number of meters, 0 or more.', 2)
    end

    if options.background ~= nil and type(options.background) ~= 'boolean' then
        error('The option "background" of "deviceLocation.watchAsync" is a boolean.', 2)
    end

    if options.owner ~= nil and type(options.owner) ~= 'table' and type(options.owner) ~= 'userdata' then
        error('An owner must be a table or a userdata, not ' .. type(options.owner) .. '.', 2)
    end

    local promise = handle:callAsync('watch', {distance = distance, precise = options.precise == true, background = options.background == true, desktopId = kDesktopId})
    tie(options.owner)
    return promise
end

-- Stops the updates of the location. Returns a promise.
function deviceLocation.stopAsync()
    release()
    return handle:callAsync('stop', {})
end

-- Returns a promise whose `await` gives the state of the permission `name`, `location`, `preciseLocation` or `backgroundLocation`, without asking the person, or `nil`, the message and a failure with the code `unsupported` and `data.missing`.
deviceLocation.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `name`, `location`, `preciseLocation` or `backgroundLocation`, that the person left after the prompt of the system, or `nil`, the message and a failure with the code `unsupported` and `data.missing`.
deviceLocation.requestPermissionAsync = permission.requestAsync

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function deviceLocation.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "device-location" has no event "%s". Its events are "changed" and "stopped".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return deviceLocation
