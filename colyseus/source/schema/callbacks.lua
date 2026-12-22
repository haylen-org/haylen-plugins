-- The listeners of the changes of a decoded state: a field of an instance that changes, an instance that changes at all, and the items that a collection adds, removes or changes. Each registration takes the options `owner`, whose end disconnects it, and returns a `colyseus.schema.Listener`. The listeners of one message run once the whole message is decoded, so each one sees the state that the message made, and a listener that raises an error stops the other listeners of the same change, while the changes after it still reach theirs and the error reaches the caller of the decoder at the end.
local SchemaType = require('colyseus.schema.schema-type')
local Decoder = require('colyseus.schema.decoder')
local Listener = require('colyseus.schema.listener')

local Callbacks = {}
Callbacks.__index = Callbacks

Callbacks.kImmediateOptions = {immediate = true, owner = true}
Callbacks.kOptions = {owner = true}

function Callbacks.new(decoder)
    local callbacks = setmetatable({decoder = decoder, tracker = decoder.tracker, triggering = false}, Callbacks)
    decoder.triggerChanges = function(changes)
        return callbacks:trigger(changes)
    end
    return callbacks
end

function Callbacks.checkOptions(options, known, name)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

function Callbacks.checkHandler(handler, name)
    if type(handler) ~= 'function' then
        error(string.format('The listener of "%s" is a function, not a %s.', name, type(handler)), 3)
    end
end

-- Returns the reference ID of an instance of the state, raising a sentence that names the method for any other value at the caller `level` levels up.
function Callbacks:instanceRefId(instance, property, name, level)
    local schemaType = SchemaType.of(instance)
    local refId = self.tracker:refIdOf(instance)
    if schemaType == nil or refId == nil then
        error(string.format('The method "%s" takes an instance of the state of the room, not a %s.', name, type(instance)), level)
    end
    if property ~= nil and schemaType.fieldsByName[property] == nil then
        error(string.format('The instance of the state has no field "%s".', tostring(property)), level)
    end
    return refId
end

-- Calls `handler(value, previousValue)` whenever a field of an instance changes, with the instance first or the root state without it, and at once with the current value unless the option `immediate` is `false`.
function Callbacks:listen(...)
    local instance, property, handler, options = self:splitInstance(...)
    options = Callbacks.checkOptions(options, Callbacks.kImmediateOptions, 'listen')
    Callbacks.checkHandler(handler, 'listen')
    local refId = self:instanceRefId(instance, property, 'listen', 3)
    local current = instance[property]
    if options.immediate ~= false and not self.triggering and current ~= nil then
        handler(current, nil)
    end
    return Listener.new(self.tracker:signalFor(refId, property):connect(handler, {owner = options.owner}))
end

-- Calls `handler()` whenever any field of an instance changes, as `onChange(instance, handler, options)`, or `handler(key, value)` whenever an item of a collection changes, as `onChange(property, handler, options)` for a collection of the root state or `onChange(instance, property, handler, options)`.
function Callbacks:onChange(first, second, third, fourth)
    if type(first) ~= 'string' and type(second) == 'function' then
        local options = Callbacks.checkOptions(third, Callbacks.kOptions, 'onChange')
        local refId = self:instanceRefId(first, nil, 'onChange', 3)
        return Listener.new(self.tracker:signalFor(refId, Decoder.kReplace):connect(second, {owner = options.owner}))
    end
    local instance, property, handler, options = self:splitInstance(first, second, third, fourth)
    options = Callbacks.checkOptions(options, Callbacks.kOptions, 'onChange')
    Callbacks.checkHandler(handler, 'onChange')
    return self:followCollection(instance, property, Decoder.kReplace, handler, options, 'onChange')
end

-- Calls `handler(value, key)` for every item that a collection adds, as `onAdd(property, handler, options)` for a collection of the root state or `onAdd(instance, property, handler, options)`, and at once for the items it holds unless the option `immediate` is `false`.
function Callbacks:onAdd(...)
    local instance, property, handler, options = self:splitInstance(...)
    options = Callbacks.checkOptions(options, Callbacks.kImmediateOptions, 'onAdd')
    Callbacks.checkHandler(handler, 'onAdd')
    return self:followCollection(instance, property, Decoder.kAdd, handler, options, 'onAdd')
end

-- Calls `handler(value, key)` for every item that a collection removes, as `onRemove(property, handler, options)` for a collection of the root state or `onRemove(instance, property, handler, options)`.
function Callbacks:onRemove(...)
    local instance, property, handler, options = self:splitInstance(...)
    options = Callbacks.checkOptions(options, Callbacks.kOptions, 'onRemove')
    Callbacks.checkHandler(handler, 'onRemove')
    return self:followCollection(instance, property, Decoder.kDelete, handler, options, 'onRemove')
end

-- Copies the fields `properties` of an instance, or all of them, into the table `target` at once unless the option `immediate` is `false`, and again whenever the instance changes.
function Callbacks:bindTo(instance, target, properties, options)
    options = Callbacks.checkOptions(options, Callbacks.kImmediateOptions, 'bindTo')
    local refId = self:instanceRefId(instance, nil, 'bindTo', 3)
    if type(target) ~= 'table' then
        error(string.format('The method "bindTo" copies into a table, not a %s.', type(target)), 2)
    end
    if properties == nil then
        properties = {}
        for _, field in pairs(SchemaType.of(instance).fields) do
            properties[#properties + 1] = field.name
        end
    end
    local copy = function()
        for _, property in ipairs(properties) do
            local value = instance[property]
            if value ~= nil then
                target[property] = value
            end
        end
    end
    if options.immediate ~= false then
        copy()
    end
    return Listener.new(self.tracker:signalFor(refId, Decoder.kReplace):connect(copy, {owner = options.owner}))
end

-- Reads the arguments of a registration that names a field of the root state, `(property, handler, options)`, or of an instance, `(instance, property, handler, options)`.
function Callbacks:splitInstance(first, second, third, fourth)
    if type(first) == 'string' then
        return self.decoder.state, first, second, third
    end
    return first, second, third, fourth
end

-- Connects a listener to the operation of the collection in a field of an instance, or waits for the field to hold a collection when it holds none yet.
function Callbacks:followCollection(instance, property, operation, handler, options, name)
    local instanceRefId = self:instanceRefId(instance, property, name, 4)
    local collection = instance[property]
    local collectionRefId = self.tracker:refIdOf(collection)
    if collectionRefId == nil then
        local listener = Listener.new(nil)
        listener.connection = self.tracker:signalFor(instanceRefId, property):connect(function(value)
            local refId = self.tracker:refIdOf(value)
            if refId == nil then
                return
            end
            listener.connection:disconnect()
            listener.connection = self.tracker:signalFor(refId, operation):connect(handler, {owner = options.owner})
        end, {owner = options.owner})
        return listener
    end
    if operation == Decoder.kAdd and options.immediate ~= false and not self.triggering then
        for key, value in collection:entries() do
            handler(value, key)
        end
    end
    return Listener.new(self.tracker:signalFor(collectionRefId, operation):connect(handler, {owner = options.owner}))
end

-- Hands the changes of a decoded message to their listeners and returns the first error that a listener raised, or `nil`.
function Callbacks:trigger(changes)
    local tracker = self.tracker
    local changedInstances = {}
    local failure = nil
    self.triggering = true
    for _, change in ipairs(changes) do
        local refId = change.refId
        if refId ~= nil and tracker:hasSignals(refId) then
            if SchemaType.of(change.ref) ~= nil then
                if not changedInstances[refId] then
                    failure = self:emit(failure, refId, Decoder.kReplace)
                end
                failure = self:emit(failure, refId, change.field, change.value, change.previousValue)
            else
                failure = self:emitItem(failure, change)
            end
            changedInstances[refId] = true
        end
    end
    self.triggering = false
    return failure
end

function Callbacks:emitItem(failure, change)
    local refId = change.refId
    local key = change.ref:publicKey(change.key)
    local operation = change.op
    if operation & Decoder.kDelete == Decoder.kDelete then
        if change.previousValue ~= nil then
            failure = self:emit(failure, refId, Decoder.kDelete, change.previousValue, key)
        end
        if operation & Decoder.kAdd == Decoder.kAdd then
            failure = self:emit(failure, refId, Decoder.kAdd, change.value, key)
        end
    elseif operation & Decoder.kAdd == Decoder.kAdd and change.previousValue ~= change.value then
        failure = self:emit(failure, refId, Decoder.kAdd, change.value, key)
    end
    if change.value ~= change.previousValue then
        failure = self:emit(failure, refId, Decoder.kReplace, key, change.value)
    end
    return failure
end

function Callbacks:emit(failure, refId, key, ...)
    local changed = self.tracker:findSignal(refId, key)
    if changed == nil then
        return failure
    end
    local ok, problem = pcall(changed.emit, changed, ...)
    if not ok and failure == nil then
        return problem
    end
    return failure
end

return Callbacks
