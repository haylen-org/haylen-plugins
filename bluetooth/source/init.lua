-- Lua API of the Bluetooth plugin, which an app loads with `require('bluetooth')`. The app is a central of Bluetooth Low Energy: it scans for devices, connects to them, finds their services and characteristics, reads and writes their values as bytes and hears the values that they notify. The app checks and asks for the permission `bluetooth` with `bluetooth.permissionAsync()` and `bluetooth.requestPermissionAsync()`, which the System Permissions plugin answers.
local bridge = require('haylen.bridge')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('bluetooth')
local bluetooth = {}

local kEvents = {changed = true, disconnected = true, found = true}

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function bluetooth.supported()
    return handle.native
end

local permission = systemPermissions.declare('bluetooth', {'bluetooth'})

-- Returns a promise whose `await` gives the state of the permission `bluetooth`, without asking the person, or `nil`, the reason and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
bluetooth.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `bluetooth` that the person left, after the prompt of the system while the state is `prompt`, or `nil`, the reason and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
bluetooth.requestPermissionAsync = permission.requestAsync

-- The base of the UUIDs that the Bluetooth SIG assigns, which a short UUID of 4 or 8 hexadecimal digits fills in.
local kBase = '-0000-1000-8000-00805f9b34fb'

-- Every UUID crosses the bridge in its full form in lowercase, which every platform answers with too.
local function uuid(value, what, level)
    if type(value) ~= 'string' then
        error(string.format('The %s is a UUID string, such as "180d" or "0000180d-0000-1000-8000-00805f9b34fb".', what), level)
    end

    local lower = value:lower()
    if lower:match('^%x%x%x%x$') then
        return '0000' .. lower .. kBase
    end
    if lower:match('^%x%x%x%x%x%x%x%x$') then
        return lower .. kBase
    end
    if lower:match('^%x%x%x%x%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%x%x%x%x%x%x%x%x$') then
        return lower
    end

    error(string.format('The %s "%s" is not a UUID. Give 4 or 8 hexadecimal digits, or the full form such as "0000180d-0000-1000-8000-00805f9b34fb".', what, value), level)
end

local function deviceId(id, name, level)
    if type(id) ~= 'string' or id == '' then
        error(string.format('The function "bluetooth.%s" takes the id of a device, a string that the event "found" gives.', name), level)
    end

    return id
end

local function checkKeys(options, keys, name)
    if options == nil then
        return {}
    end

    if type(options) ~= 'table' then
        error(string.format('The options of "bluetooth.%s" are a table.', name), 3)
    end

    for key in pairs(options) do
        if not keys[key] then
            error(string.format('Unknown option "%s".', tostring(key)), 3)
        end
    end

    return options
end

local function target(id, service, characteristic, name)
    return {id = deviceId(id, name, 4), service = uuid(service, 'service', 4), characteristic = uuid(characteristic, 'characteristic', 4)}
end

local kScanKeys = {services = true, seconds = true, owner = true, cancel = true}

-- Scans for devices that advertise, and returns a promise whose `await` gives `{}` once the scan ends: after `seconds`, 10 by default, after `bluetooth.stopScanAsync()`, or when its `owner` ends or its `cancel` is cancelled, which fail it with the code `cancelled`. The devices reach the listeners of the event `found`. On the web the browser shows its chooser instead, as the README describes.
function bluetooth.scanAsync(options)
    options = checkKeys(options, kScanKeys, 'scanAsync')

    if options.services ~= nil and type(options.services) ~= 'table' then
        error('The "services" of a scan are a list of UUIDs.', 2)
    end
    local services = {}
    for index, service in ipairs(options.services or {}) do
        services[index] = uuid(service, 'service', 3)
    end

    local seconds = options.seconds or 10
    if type(seconds) ~= 'number' or seconds ~= seconds or seconds <= 0 then
        error('The "seconds" of a scan are a number above 0.', 2)
    end

    -- The call gives up when its owner ends or its cancellation is cancelled, and the native part then stops the scan.
    return handle:callAsync('scan', {services = services, seconds = seconds}, {owner = options.owner, cancel = options.cancel})
end

-- Stops the scan that runs, whose call then gives `{}`. Returns a promise whose `await` gives `{}`.
function bluetooth.stopScanAsync()
    return handle:callAsync('stopScan', {})
end

local kConnectKeys = {timeout = true}

-- Connects to the device `id` and returns a promise whose `await` gives `{id, name}`. The option `timeout` gives up after its seconds, which also stops the attempt.
function bluetooth.connectAsync(id, options)
    options = checkKeys(options, kConnectKeys, 'connectAsync')
    return handle:callAsync('connect', {id = deviceId(id, 'connectAsync', 3)}, {timeout = options.timeout})
end

-- Disconnects from the device `id`. Returns a promise whose `await` gives `{}`.
function bluetooth.disconnectAsync(id)
    return handle:callAsync('disconnect', {id = deviceId(id, 'disconnectAsync', 3)})
end

-- Returns a promise whose `await` gives the list of the UUIDs of the services of the connected device `id`.
function bluetooth.servicesAsync(id)
    return handle:callAsync('services', {id = deviceId(id, 'servicesAsync', 3)})
end

-- Returns a promise whose `await` gives the list of the characteristics of a service of the connected device `id`, each `{uuid, properties}`, where `properties` lists `'read'`, `'write'`, `'writeWithoutResponse'`, `'notify'` and `'indicate'`.
function bluetooth.characteristicsAsync(id, service)
    return handle:callAsync('characteristics', {id = deviceId(id, 'characteristicsAsync', 3), service = uuid(service, 'service', 3)})
end

-- Reads a characteristic and returns a promise whose `await` gives `{value}`, with the value as a string of bytes.
function bluetooth.readAsync(id, service, characteristic)
    return handle:callAsync('read', target(id, service, characteristic, 'readAsync'))
end

local kWriteKeys = {response = true}

-- Writes the string of bytes `bytes` into a characteristic. The option `response`, `true` by default, waits for the device to confirm the write, and `false` writes without a response. Returns a promise whose `await` gives `{}`.
function bluetooth.writeAsync(id, service, characteristic, bytes, options)
    options = checkKeys(options, kWriteKeys, 'writeAsync')

    if type(bytes) ~= 'string' then
        error('The function "bluetooth.writeAsync" takes the value as a string of bytes.', 2)
    end
    if options.response ~= nil and type(options.response) ~= 'boolean' then
        error('The option "response" of "bluetooth.writeAsync" is a boolean.', 2)
    end

    local params = target(id, service, characteristic, 'writeAsync')
    params.value = bridge.bytes(bytes)
    params.response = options.response ~= false

    return handle:callAsync('write', params)
end

-- Turns on the notifications or indications of a characteristic, whose values reach the listeners of the event `changed`. Returns a promise whose `await` gives `{}`.
function bluetooth.subscribeAsync(id, service, characteristic)
    return handle:callAsync('subscribe', target(id, service, characteristic, 'subscribeAsync'))
end

-- Turns the notifications of a characteristic off. Returns a promise whose `await` gives `{}`.
function bluetooth.unsubscribeAsync(id, service, characteristic)
    return handle:callAsync('unsubscribe', target(id, service, characteristic, 'unsubscribeAsync'))
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function bluetooth.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "bluetooth" has no event "%s". Its events are "changed", "disconnected" and "found".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return bluetooth
