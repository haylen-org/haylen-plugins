-- Lua API of the local plugin of the sample, which an app loads with `require('permission-states')`. It owns a permission of every state, which its native part on Apple platforms, Android and the web registers through the System Permissions plugin: `held` is granted, `asked` is the permission of notifications, which shows the prompt of the system, `refused` is denied, `untold` is unknown and `absent` is unsupported.
local bridge = require('haylen.bridge')
local systemPermissions = require('system-permissions')

local handle = bridge.plugin('permission-states')
local states = {}

local permission = systemPermissions.declare('permission-states', {'held', 'asked', 'refused', 'untold', 'absent'})

states.names = {'held', 'asked', 'refused', 'untold', 'absent'}

-- Returns a promise whose `await` gives the state of the permission `name`, without asking, or `nil`, the message and a failure with the code `unsupported`.
states.permissionAsync = permission.stateAsync

-- Returns a promise whose `await` gives the state of the permission `name` that the person left, after the prompt of the system while the state is `prompt`.
states.requestPermissionAsync = permission.requestAsync

-- Uses the permission `name`, which the native part asks for first. Returns a promise whose `await` gives a sentence, or `nil`, the message and a failure with the code `denied` or `unsupported`.
function states.use(name)
    return handle:callAsync('use', {name = name})
end

return states
