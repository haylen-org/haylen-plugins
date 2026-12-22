-- The structures of a decoded state by the reference ID that the server gives each one, with how many places hold each structure, so a structure that no place holds anymore leaves once a message is decoded, together with the listeners of its changes.
local signal = require('haylen.signal')
local SchemaType = require('colyseus.schema.schema-type')

local Tracker = {}
Tracker.__index = Tracker

function Tracker.new()
    return setmetatable({refs = {}, refCount = {}, refIds = setmetatable({}, {__mode = 'k'}), deleted = {}, deletedOrder = {}, signals = {}}, Tracker)
end

-- Returns the reference ID of a structure, or `nil` for a value that is none.
function Tracker:refIdOf(value)
    if type(value) ~= 'table' then
        return nil
    end
    return self.refIds[value]
end

function Tracker:addRef(refId, ref, increment)
    self.refs[refId] = ref
    self.refIds[ref] = refId
    if increment then
        self.refCount[refId] = (self.refCount[refId] or 0) + 1
    end
    self.deleted[refId] = nil
end

-- Counts one place less that holds a structure, which leaves at the next collection once no place holds it. A structure that the tracker does not count is left alone, since a server may name a structure that it already removed.
function Tracker:removeRef(refId)
    local count = self.refCount[refId]
    if count == nil or count == 0 then
        return
    end
    count = count - 1
    self.refCount[refId] = count
    if count <= 0 and not self.deleted[refId] then
        self.deleted[refId] = true
        self.deletedOrder[#self.deletedOrder + 1] = refId
    end
end

-- Removes the structures that no place holds anymore, with the structures that only they held and the listeners of each.
function Tracker:collect()
    local order = self.deletedOrder
    local done = {}
    local position = 1
    while position <= #order do
        local refId = order[position]
        position = position + 1
        if self.deleted[refId] and not done[refId] and (self.refCount[refId] or 0) <= 0 then
            done[refId] = true
            self:releaseChildren(self.refs[refId])
            self.refs[refId] = nil
            self.refCount[refId] = nil
            self:clearSignals(refId)
        end
    end
    self.deleted = {}
    self.deletedOrder = {}
end

function Tracker:releaseChild(child)
    local childRefId = self:refIdOf(child)
    if childRefId ~= nil and not self.deleted[childRefId] then
        self:removeRef(childRefId)
    end
end

function Tracker:releaseChildren(ref)
    if ref == nil then
        return
    end
    local schemaType = SchemaType.of(ref)
    if schemaType ~= nil then
        for _, field in pairs(schemaType.fields) do
            self:releaseChild(ref[field.name])
        end
        return
    end
    if ref.childType.kind ~= 'schema' then
        return
    end
    ref:forEachWire(function(child)
        self:releaseChild(child)
    end)
end

-- Returns the signal of the changes of a structure under `key`, a field name or an operation, making it the first time.
function Tracker:signalFor(refId, key)
    local signals = self.signals[refId]
    if signals == nil then
        signals = {}
        self.signals[refId] = signals
    end
    local changed = signals[key]
    if changed == nil then
        changed = signal.newSignal()
        signals[key] = changed
    end
    return changed
end

function Tracker:findSignal(refId, key)
    local signals = self.signals[refId]
    return signals and signals[key]
end

function Tracker:hasSignals(refId)
    return self.signals[refId] ~= nil
end

function Tracker:clearSignals(refId)
    local signals = self.signals[refId]
    if signals == nil then
        return
    end
    for _, changed in pairs(signals) do
        changed:clear()
    end
    self.signals[refId] = nil
end

-- Forgets every structure and disconnects every listener, once the room ends.
function Tracker:clear()
    for refId in pairs(self.signals) do
        self:clearSignals(refId)
    end
    self.refs = {}
    self.refCount = {}
    self.deleted = {}
    self.deletedOrder = {}
end

return Tracker
