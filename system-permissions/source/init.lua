-- Lua API of the System Permissions plugin, which an app loads with `require('system-permissions')`. The Lua module of each plugin that owns a permission declares it here when it loads, and a check or a request is the bridge call `<id>.permission` or `<id>.requestPermission` of that plugin with the parameters `{name}`.
local bridge = require('haylen.bridge')

local systemPermissions = {}

-- The plugin that owns each permission, `{id, handle, names}`, by the name of the permission.
local owners = {}

local function describeNames(names)
    local quoted = {}
    for index, name in ipairs(names) do
        quoted[index] = '"' .. name .. '"'
    end
    if #quoted == 1 then
        return quoted[1]
    end
    return table.concat(quoted, ', ', 1, #quoted - 1) .. ' and ' .. quoted[#quoted]
end

-- Calls the native part of the owner, whose answer is the state, or a failure with the code `unsupported`, the reason and `data.missing`.
local function ask(name, method, level)
    local owner = owners[name]
    if owner == nil then
        error(string.format('The permission "%s" belongs to no plugin that the app loaded. Each plugin declares the permissions it owns in its "plugin.json", and its Lua module declares them when the app requires it.', tostring(name)), level + 1)
    end

    return owner.handle:callAsync(method, {name = name})
end

-- The Lua modules of the plugins take the id of their plugin in camelCase, such as `deviceCamera` of `device-camera`.
local function moduleName(id)
    return (id:gsub('%-(%w)', string.upper))
end

-- A plugin with one permission takes it without a name, and a plugin with several takes the name of one of them.
local function pick(owner, name, method)
    if name == nil and #owner.names == 1 then
        return owner.names[1]
    end
    for _, owned in ipairs(owner.names) do
        if owned == name then
            return name
        end
    end
    if name == nil then
        error(string.format('The plugin "%s" owns the permissions %s, so "%s.%s" takes the name of one of them.', owner.id, describeNames(owner.names), moduleName(owner.id), method), 3)
    end
    error(string.format('The plugin "%s" owns no permission "%s". It owns %s.', owner.id, tostring(name), describeNames(owner.names)), 3)
end

-- Declares the permissions `names` that the plugin `id` owns, which its Lua module does when it loads, and returns the table that the plugin offers to the app, whose `state(name)` and `request(name)` take the name of one of its permissions, or nothing for a plugin with one. A module that loads again, such as after a reload, declares them again.
function systemPermissions.declare(id, names)
    if type(id) ~= 'string' or id == '' then
        error('The function "systemPermissions.declare" takes the id of a plugin.', 2)
    end
    if type(names) ~= 'table' or #names == 0 then
        error(string.format('The plugin "%s" declares its permissions as a list of their names.', id), 2)
    end

    local owner = {id = id, handle = bridge.plugin(id), names = {}}
    for index, name in ipairs(names) do
        if type(name) ~= 'string' or name == '' then
            error(string.format('The plugin "%s" declares its permissions as a list of their names.', id), 2)
        end
        local other = owners[name]
        if other ~= nil and other.id ~= id then
            error(string.format('The permission "%s" belongs to the plugin "%s", so the plugin "%s" cannot declare it too. One plugin of an app owns each permission.', name, other.id, id), 2)
        end
        owner.names[index] = name
    end
    for _, name in ipairs(owner.names) do
        owners[name] = owner
    end

    return {
        stateAsync = function(name) return ask(pick(owner, name, 'permissionAsync'), 'permission', 2) end,
        requestAsync = function(name) return ask(pick(owner, name, 'requestPermissionAsync'), 'requestPermission', 2) end,
    }
end

-- Returns a promise whose `await` gives the state of the permission `name`, as far as the platform tells it, without asking the person: `'granted'`, `'prompt'`, `'denied'` or `'unknown'`. A platform without the capability fails it with the code `unsupported` and the reason.
function systemPermissions.stateAsync(name)
    return ask(name, 'permission', 2)
end

-- Returns a promise whose `await` gives the state that the person left, after the prompt of the system where the state is `'prompt'`. A platform without the capability, or a project that lacks what the prompt needs, fails it with the code `unsupported`, the reason and, for the project, `data.missing`.
function systemPermissions.requestAsync(name)
    return ask(name, 'requestPermission', 2)
end

return systemPermissions
