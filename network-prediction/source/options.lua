-- The options of a prediction session, which it reads and checks before the session of the match exists. Every other option goes to `networkReplication.newSession`. Each function raises its error at the code of the app that called `networkPrediction.newSession`.
local snapshots = require('haylen.snapshots')
local Values = require('network-prediction.values')

local Options = {}

Options.kOwn = {step = true, accept = true, data = true, commandSize = true, predicted = true, tolerances = true, smoothing = true, maxPrediction = true, maxRewind = true, snapshots = true}
Options.kAppStates = {}

function Options.integer(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if math.type(value) ~= 'integer' or value < low or value > high then
        error(string.format('The option "%s" of "networkPrediction.newSession" is an integer from %d to %d.', key, low, high), 3)
    end
    return value
end

function Options.number(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if type(value) ~= 'number' or value ~= value or value < low or value > high then
        error(string.format('The option "%s" of "networkPrediction.newSession" is a number from %g to %g.', key, low, high), 3)
    end
    return value
end

function Options.step(options)
    if type(options.step) ~= 'function' then
        error(string.format('The option "step" of "networkPrediction.newSession" is the function that runs one step of the simulation, not a %s.', type(options.step)), 3)
    end
    return options.step
end

function Options.accept(options)
    if options.accept ~= nil and type(options.accept) ~= 'function' then
        error(string.format('The option "accept" of "networkPrediction.newSession" is the function that takes a player into the match, not a %s.', type(options.accept)), 3)
    end
    return options.accept
end

-- Reads the types of the objects into tables by name, with the fields of each one by name and in their order. The state replicator checks the types whole, so this reads only what is there.
function Options.types(options)
    if type(options.types) ~= 'table' then
        error('The option "types" of "networkPrediction.newSession" is the list of the types of the objects of the match, not a ' .. type(options.types) .. '.', 3)
    end
    local types = {}
    for _, description in ipairs(options.types) do
        if type(description) == 'table' and type(description.name) == 'string' and type(description.fields) == 'table' then
            types[description.name] = Options.fields(description.fields)
        end
    end
    return types
end

function Options.fields(described)
    local fields = {}
    local byName = {}
    for _, field in ipairs(described) do
        if type(field) == 'table' and type(field.name) == 'string' then
            local kind = field.kind or 'number'
            local item = {name = field.name, kind = kind, audience = field.audience or 'everyone', byOwner = field.writer == 'owner', interpolate = field.interpolate == true, snapDistance = field.snapDistance or 0, tolerance = Values.tolerance({kind = kind, min = field.min, max = field.max, precision = field.precision})}
            fields[#fields + 1] = item
            byName[item.name] = item
        end
    end
    return {fields = fields, byName = byName}
end

-- Marks the types whose objects every player predicts, whoever owns them.
function Options.predicted(options, types)
    local names = {}
    if options.predicted ~= nil and type(options.predicted) ~= 'table' then
        error('The option "predicted" of "networkPrediction.newSession" is a list of names of the option "types", not a ' .. type(options.predicted) .. '.', 3)
    end
    for _, name in ipairs(options.predicted or {}) do
        if types[name] == nil then
            error(string.format('The option "predicted" of "networkPrediction.newSession" names "%s", which is no type of the option "types".', tostring(name)), 3)
        end
        types[name].predicted = true
        names[#names + 1] = name
    end
    table.sort(names)
    return table.concat(names, '\n')
end

-- Takes the tolerances of the app over the ones that the precision of a field gives.
function Options.tolerances(options, types)
    if options.tolerances ~= nil and type(options.tolerances) ~= 'table' then
        error('The option "tolerances" of "networkPrediction.newSession" is a table of tables, the largest error of each field by the names of its type and of the field, not a ' .. type(options.tolerances) .. '.', 3)
    end
    for name, tolerances in pairs(options.tolerances or {}) do
        for fieldName, tolerance in pairs(type(tolerances) == 'table' and tolerances or {[''] = tolerances}) do
            local field = types[name] and types[name].byName[fieldName]
            if field == nil or type(tolerance) ~= 'number' or not (tolerance >= 0) then
                error(string.format('The option "tolerances" of "networkPrediction.newSession" gives "%s.%s" a value that is no error of a field, a number of 0 or more under the names of a type and of one of its fields.', tostring(name), tostring(fieldName)), 3)
            end
            field.tolerance = tolerance
        end
    end
end

-- The snapshots of the app are functions of the module, which these methods call as those of a `Snapshots` object.
for _, name in ipairs({'save', 'restore', 'discard'}) do
    Options.kAppStates[name] = function(_, step) return snapshots[name](step) end
end

-- Reads the snapshots of the simulation, which are those of the app unless the options give an object of `snapshots.newSnapshots`.
function Options.snapshots(options)
    local states = options.snapshots
    if states == nil then
        return Options.kAppStates
    end
    if type(states) ~= 'userdata' then
        error('The option "snapshots" of "networkPrediction.newSession" is an object of "snapshots.newSnapshots", not a ' .. type(states) .. '.', 3)
    end
    return states
end

-- Refuses a match that goes on with another player, since the commands and the predictions of a session belong to one authority.
function Options.migration(options)
    if options.migration then
        error('The option "migration" belongs to "networkReplication.newSession" alone, since a session of "networkPrediction.newSession" ends when its authority leaves.', 3)
    end
end

-- The options that the session of the match takes as they are.
function Options.forMatch(options)
    local rest = {}
    for key, value in pairs(options) do
        if not Options.kOwn[key] then
            rest[key] = value
        end
    end
    return rest
end

return Options
