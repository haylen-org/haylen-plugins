-- Lua API of the App Tracking Transparency plugin, which an app loads with `require('app-tracking-transparency')`. The plugin owns the permission `tracking`, which the app checks and asks for with `tracking.permissionAsync()` and `tracking.requestPermissionAsync()` through the System Permissions plugin, and which Android and the web answer with `granted`, since they show no prompt for it.
local bridge = require('haylen.bridge')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('app-tracking-transparency')
local tracking = {}

local permission = systemPermissions.declare('app-tracking-transparency', {'tracking'})

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function tracking.supported()
    return handle.native
end

-- Returns a promise whose `await` gives the state of the permission `tracking`, without asking the person, or `nil`, the message and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
tracking.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `tracking` that the person left, after the prompt of the system while the state is `prompt`, or `nil`, the message and a failure with the code `unsupported` and `data.missing` for a requirement that the project lacks.
tracking.requestPermissionAsync = permission.requestAsync

-- Returns a promise whose `await` gives `{id}`, the advertising identifier of the device on Apple platforms. It asks for the permission `tracking` first where the person has not answered yet, and fails with the code `denied` while the person does not allow tracking. Android and the web fail it with the code `unsupported`.
function tracking.advertisingIdAsync()
    return handle:callAsync('advertisingId')
end

return tracking
