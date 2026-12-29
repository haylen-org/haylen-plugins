-- Lua API of the Device Camera plugin, which an app loads with `require('device-camera')`. The native part of each platform captures the camera into the video stream `camera` and answers the permission `camera`, which the app checks and asks for with `deviceCamera.permissionAsync()` and `deviceCamera.requestPermissionAsync()` through the System Permissions plugin.
local async = require('async')
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('device-camera')
local deviceCamera = {}

local kEvents = {stopped = true}

local permission = systemPermissions.declare('device-camera', {'camera'})

local kFacings = {front = true, back = true, external = true}
local kDefaultWidth = 640
local kDefaultHeight = 480

-- Resolves the wait of the task that ties the running capture to its owner.
local releaseOwner = nil

local function release()
    local resolve = releaseOwner
    releaseOwner = nil
    if resolve then
        resolve()
    end
end

-- Returns the guard that the task of an owner closes as it ends, which stops the capture while `resolve` still ties it to that owner.
local function guardCapture(resolve)
    return setmetatable({}, {__close = function()
        if releaseOwner == resolve then
            releaseOwner = nil
            handle:send('stop')
        end
    end})
end

-- Runs a task that the owner holds, whose end stops the capture: the owner ends the task, which closes its guard, while a stop or another start resolves its wait first.
local function tie(owner)
    release()
    if owner == nil then
        return
    end

    local released, resolve = async.deferred()
    releaseOwner = resolve
    haylen.spawn(function()
        local guard <close> = guardCapture(resolve)
        released:await()
    end, {owner = owner})
end

local function readSize(options, key, default)
    local value = options[key]
    if value == nil then
        return default
    end
    if math.type(value) ~= 'integer' or value <= 0 then
        error('The option "' .. key .. '" of "deviceCamera.startAsync" is a positive integer of pixels.', 3)
    end
    return value
end

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function deviceCamera.supported()
    return handle.native
end

-- Returns a promise whose `await` gives the list of the cameras, each `{id, name, facing}`, after it asked for the permission `camera` where the app does not hold it yet.
function deviceCamera.camerasAsync()
    return handle:callAsync('cameras', {})
end

-- Starts the camera that `options.camera` names by its id, the first one that faces `options.facing`, or the default camera of the system, at the size of its format closest to `options.width` by `options.height`. The frames reach the video stream of `deviceCamera.stream()`, and `options.owner` ends the capture together with itself. Returns a promise whose `await` gives `{id, name, facing, width, height}`.
function deviceCamera.startAsync(options)
    options = options or {}
    for key in pairs(options) do
        if key ~= 'camera' and key ~= 'facing' and key ~= 'width' and key ~= 'height' and key ~= 'owner' then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    if options.camera ~= nil and type(options.camera) ~= 'string' then
        error('The option "camera" of "deviceCamera.startAsync" is the id of a camera that "deviceCamera.camerasAsync" lists.', 2)
    end
    if options.facing ~= nil and not kFacings[options.facing] then
        error('The option "facing" of "deviceCamera.startAsync" is "front", "back" or "external", not "' .. tostring(options.facing) .. '".', 2)
    end
    if options.camera ~= nil and options.facing ~= nil then
        error('The options "camera" and "facing" of "deviceCamera.startAsync" exclude each other.', 2)
    end
    if options.owner ~= nil and type(options.owner) ~= 'table' and type(options.owner) ~= 'userdata' then
        error('An owner must be a table or a userdata, not ' .. type(options.owner) .. '.', 2)
    end

    local params = {camera = options.camera, facing = options.facing, width = readSize(options, 'width', kDefaultWidth), height = readSize(options, 'height', kDefaultHeight)}
    local promise = handle:callAsync('start', params)
    tie(options.owner)
    return promise
end

-- Stops the camera. Returns a promise.
function deviceCamera.stopAsync()
    release()
    return handle:callAsync('stop', {})
end

-- Returns the video stream of the camera, whose `texture` draws the newest frame, or `nil` until a camera started once in the process.
function deviceCamera.stream()
    return handle:videoStream('camera')
end

-- Takes a photo from the newest frame of the camera. Returns a promise whose `await` gives `{jpeg, width, height}`, with the bytes of a JPEG file in `jpeg`.
function deviceCamera.takePhotoAsync()
    return handle:callAsync('takePhoto', {})
end

-- Returns a promise whose `await` gives the state of the permission `camera`, without asking the person, or `nil`, the message and a failure with the code `unsupported` and `data.missing`. The name is optional, since the plugin owns one permission.
deviceCamera.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `camera` that the person left, after the prompt of the system while the state is `prompt`, or `nil`, the message and a failure with the code `unsupported` and `data.missing`. The name is optional, since the plugin owns one permission.
deviceCamera.requestPermissionAsync = permission.requestAsync

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function deviceCamera.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "device-camera" has no event "%s". Its only event is "stopped".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return deviceCamera
