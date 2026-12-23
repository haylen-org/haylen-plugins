-- Lua API of the Device Camera plugin, which an app loads with `require('device-camera')`. The native part of each platform captures the camera into the video stream `camera` and answers the permission `camera`, which the app checks and asks for with `deviceCamera.permission()` and `deviceCamera.requestPermission()` through the System Permissions plugin.
local async = require('async')
local bridge = require('haylen.bridge')
local systemPermissions = require('system-permissions')
local scene = require('haylen.scene')

local handle = bridge.plugin('device-camera')
local deviceCamera = {}

local permission = systemPermissions.declare('device-camera', {'camera'})

local kFacings = {front = true, back = true, external = true}
local kDefaultWidth = 640
local kDefaultHeight = 480

-- The capture belongs to the process, so the module of every app that starts, such as one that restarted, stops what an earlier app left running.
handle:send('reset')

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
    scene.spawn(owner, function()
        local guard <close> = guardCapture(resolve)
        released:await()
    end)
end

local function readSize(options, key, default)
    local value = options[key]
    if value == nil then
        return default
    end
    if math.type(value) ~= 'integer' or value <= 0 then
        error('The option "' .. key .. '" of "deviceCamera.start" is a positive integer of pixels.', 3)
    end
    return value
end

-- Returns a promise whose `await` gives the list of the cameras, each `{id, name, facing}`, after it asked for the permission `camera` where the app does not hold it yet.
function deviceCamera.cameras()
    return handle:callAsync('cameras', {})
end

-- Starts the camera that `options.camera` names by its id, the first one that faces `options.facing`, or the default camera of the system, at the size of its format closest to `options.width` by `options.height`. The frames reach the video stream of `deviceCamera.stream()`, and `options.owner` ends the capture together with itself. Returns a promise whose `await` gives `{id, name, facing, width, height}`.
function deviceCamera.start(options)
    options = options or {}
    for key in pairs(options) do
        if key ~= 'camera' and key ~= 'facing' and key ~= 'width' and key ~= 'height' and key ~= 'owner' then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    if options.camera ~= nil and type(options.camera) ~= 'string' then
        error('The option "camera" of "deviceCamera.start" is the id of a camera that "deviceCamera.cameras" lists.', 2)
    end
    if options.facing ~= nil and not kFacings[options.facing] then
        error('The option "facing" of "deviceCamera.start" is "front", "back" or "external", not "' .. tostring(options.facing) .. '".', 2)
    end
    if options.camera ~= nil and options.facing ~= nil then
        error('The options "camera" and "facing" of "deviceCamera.start" exclude each other.', 2)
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
function deviceCamera.stop()
    release()
    return handle:callAsync('stop', {})
end

-- Returns the video stream of the camera, whose `texture` draws the newest frame, or `nil` until a camera started once in the process.
function deviceCamera.stream()
    return handle:videoStream('camera')
end

-- Takes a photo from the newest frame of the camera. Returns a promise whose `await` gives `{jpeg, width, height}`, with the bytes of a JPEG file in `jpeg`.
function deviceCamera.takePhoto()
    return handle:callAsync('takePhoto', {})
end

-- Calls `listener({message, code})` when the camera stops by itself, such as when the system takes it away, and returns the connection of the listener. The table `options` takes `owner`.
function deviceCamera.onStopped(listener, options)
    return handle:on('stopped', listener, options)
end

-- Returns a promise whose `await` gives the state of the permission `camera`, without asking the person, or `nil`, the message and a failure with the code `unsupported` and `data.missing`. The name is optional, since the plugin owns one permission.
deviceCamera.permission = permission.state

-- Returns a promise whose `await` gives the state of the permission `camera` that the person left, after the prompt of the system while the state is `prompt`, or `nil`, the message and a failure with the code `unsupported` and `data.missing`. The name is optional, since the plugin owns one permission.
deviceCamera.requestPermission = permission.request

return deviceCamera
