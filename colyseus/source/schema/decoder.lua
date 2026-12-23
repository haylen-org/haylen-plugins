-- Decodes the state of a room and its patches, in the binary form of Colyseus schemas, into plain Lua tables. A message is a run of structures: the byte 255 and a reference ID switch to a structure, and the operations that follow add, replace, move or delete its fields or items. The decoder keeps every structure by its reference ID, collects the structures that no place holds anymore once a message ends, and hands the changes of the message to the listeners of `colyseus.schema.callbacks`. The bytes come from a server, so a message that ends early or names a value it cannot hold fails with a sentence instead of a Lua error, and the state keeps what the message changed before the damage.
local log = require('haylen.log')
local Reader = require('colyseus.schema.reader')
local SchemaType = require('colyseus.schema.schema-type')
local Tracker = require('colyseus.schema.tracker')
local ArraySchema = require('colyseus.schema.array-schema')
local MapSchema = require('colyseus.schema.map-schema')
local CollectionSchema = require('colyseus.schema.collection-schema')

local Decoder = {}
Decoder.__index = Decoder

Decoder.kSwitchToStructure = 255
Decoder.kTypeId = 213

Decoder.kReplace = 0
Decoder.kClear = 10
Decoder.kReverse = 15
Decoder.kMove = 32
Decoder.kDeleteByRefId = 33
Decoder.kDelete = 64
Decoder.kDeleteAndMove = 96
Decoder.kAdd = 128
Decoder.kAddByRefId = 129
Decoder.kMoveAndAdd = 160
Decoder.kDeleteAndAdd = 192

-- The farthest past the end of an array that an item may land, which bounds the memory that the holes of one message take.
Decoder.kMaxArrayGap = 65536

-- What an operation returns when its structure has no field or item at the index it names, so the decoder skips to the next structure that it knows.
Decoder.kMismatch = setmetatable({}, {__name = 'colyseus.schema.Decoder.mismatch'})

-- Makes the decoder of a state whose root has the type `rootType`, with the types of the server by their IDs in `types`.
function Decoder.new(types, rootType)
    local decoder = setmetatable({types = types, tracker = Tracker.new(), currentRefId = 0, currentRef = nil, resyncVisited = nil, resyncDamaged = false, skipped = false, warned = false, triggerChanges = nil}, Decoder)
    decoder.state = rootType:newInstance()
    decoder.tracker:addRef(0, decoder.state, true)
    return decoder
end

function Decoder.newCollection(valueType)
    local kind = valueType.collection
    if kind == 'array' then
        return ArraySchema.new(valueType.child)
    elseif kind == 'map' then
        return MapSchema.new(valueType.child)
    end
    return CollectionSchema.new(kind, valueType.child)
end

-- Decodes a message from the position `first` up to `last` and returns `true`, or `false` and the sentence of what is damaged. The listeners hear the changes either way, and an error that a listener raised reaches the caller once the state is consistent again.
function Decoder:decode(bytes, first, last)
    local changes = self.triggerChanges and {} or nil
    local reader = Reader.new(bytes, first, last)
    self.skipped = false
    local ok, failure = pcall(self.decodeStructures, self, reader, changes)
    Decoder.endStructure(self.currentRef)
    if not ok and not Reader.isDamaged(failure) then
        error(failure, 0)
    end
    if not ok then
        self.resyncDamaged = true
    end
    if self.resyncVisited ~= nil then
        self:resyncSweep(changes)
    end
    if self.skipped and not self.warned then
        self.warned = true
        log.warning('A state of the Colyseus room named fields or structures that this client does not know, which it skipped. The schemas of the client and the server differ.')
    end
    local listenerError = nil
    if changes ~= nil then
        listenerError = self.triggerChanges(changes)
    end
    self.tracker:collect()
    if listenerError ~= nil then
        error(listenerError, 0)
    end
    if not ok then
        return false, failure.message
    end
    return true
end

-- Decodes a full snapshot of the state over the state that the decoder holds, such as after a reconnection, and removes every item that the snapshot does not hold, as if the client had heard each deletion.
function Decoder:decodeResync(bytes, first, last)
    self.resyncVisited = {}
    self.resyncDamaged = false
    local ok, result, message = pcall(self.decode, self, bytes, first, last)
    self.resyncVisited = nil
    if not ok then
        error(result, 0)
    end
    return result, message
end

function Decoder:decodeStructures(reader, changes)
    local ref = self.state
    self.currentRefId = 0
    self.currentRef = ref
    while reader:hasMore() do
        if reader:peek() == Decoder.kSwitchToStructure then
            reader:skip(1)
            Decoder.endStructure(ref)
            local nextRefId = Decoder.readIndex(reader)
            local nextRef = self.tracker.refs[nextRefId]
            if nextRef == nil then
                self:skipStructure(reader)
            else
                ref = nextRef
                self.currentRefId = nextRefId
                self.currentRef = ref
            end
        elseif self:decodeOperation(ref, reader, changes) == Decoder.kMismatch then
            self:skipStructure(reader)
        end
    end
end

function Decoder.endStructure(ref)
    if ref ~= nil and ref.kind == 'array' then
        ref:onDecodeEnd()
    end
end

-- Skips the bytes up to the next switch to a structure that the decoder knows.
function Decoder:skipStructure(reader)
    self.skipped = true
    if self.resyncVisited ~= nil then
        self.resyncDamaged = true
    end
    while reader:hasMore() do
        if reader:peek() == Decoder.kSwitchToStructure then
            local probe = Reader.new(reader.bytes, reader.position + 1, reader.last)
            local ok, refId = pcall(probe.readNumber, probe)
            if not ok and not Reader.isDamaged(refId) then
                error(refId, 0)
            end
            if ok and self.tracker.refs[refId] ~= nil then
                return
            end
        end
        reader:skip(1)
    end
end

-- Reads a reference ID or an index, which is a whole number from 0.
function Decoder.readIndex(reader)
    local value = math.tointeger(reader:readNumber())
    if value == nil or value < 0 then
        Reader.fail('An index or a reference of the state is not a whole number from 0.')
    end
    return value
end

function Decoder:instanceType(reader, default)
    if reader:hasMore() and reader:peek() == Decoder.kTypeId then
        reader:skip(1)
        local typeId = Decoder.readIndex(reader)
        return self.types[typeId] or default
    end
    return default
end

function Decoder.deleteByIndex(ref, index)
    local schemaType = SchemaType.of(ref)
    if schemaType ~= nil then
        ref[schemaType.fields[index].name] = nil
        return
    end
    ref:deleteByIndex(index)
end

function Decoder:decodeOperation(ref, reader, changes)
    if SchemaType.of(ref) ~= nil then
        return self:decodeSchemaOperation(ref, reader, changes)
    elseif ref.kind == 'array' then
        return self:decodeArrayOperation(ref, reader, changes)
    end
    return self:decodeKeyValueOperation(ref, reader, changes)
end

-- Decodes the value of an operation at `index` of `ref`, whose current value is `previousValue`, and keeps the count of the places that hold each structure.
function Decoder:decodeValue(operation, ref, index, previousValue, valueType, reader, changes)
    local tracker = self.tracker
    if operation & Decoder.kDelete == Decoder.kDelete then
        local previousRefId = tracker:refIdOf(previousValue)
        if previousRefId ~= nil then
            tracker:removeRef(previousRefId)
        end
        if operation ~= Decoder.kDeleteAndAdd then
            Decoder.deleteByIndex(ref, index)
        end
    end
    if operation == Decoder.kDelete then
        return nil
    end

    local kind = valueType.kind
    if kind == 'primitive' then
        return reader:readPrimitive(valueType.primitive)
    elseif kind == 'quantized' then
        return SchemaType.readQuantized(reader, valueType.quantized)
    elseif kind == 'schema' then
        return self:decodeSchemaValue(operation, previousValue, valueType, reader)
    end
    return self:decodeCollectionValue(operation, previousValue, valueType, reader, changes)
end

function Decoder:decodeSchemaValue(operation, previousValue, valueType, reader)
    local tracker = self.tracker
    local refId = Decoder.readIndex(reader)
    local value = tracker.refs[refId]
    if value ~= nil and SchemaType.of(value) == nil then
        Reader.fail('A field of the state names a collection where it holds a schema.')
    end
    if operation & Decoder.kAdd == Decoder.kAdd then
        local childType = self:instanceType(reader, valueType.schema)
        if value == nil then
            value = childType:newInstance()
        end
        tracker:addRef(refId, value, value ~= previousValue or operation == Decoder.kDeleteAndAdd)
    end
    return value
end

-- Decodes a collection, which keeps the same Lua table while the server keeps its reference ID. A collection that replaces another one tells the listeners of the other one that its items left.
function Decoder:decodeCollectionValue(operation, previousValue, valueType, reader, changes)
    local tracker = self.tracker
    local refId = Decoder.readIndex(reader)
    if self.resyncVisited ~= nil then
        self:resyncMarkPresent(refId)
    end
    local value = tracker.refs[refId]
    if value == nil then
        value = Decoder.newCollection(valueType)
    elseif SchemaType.of(value) ~= nil or value.kind ~= valueType.collection then
        Reader.fail('A field of the state names a structure of another kind than its own.')
    end

    local previousRefId = tracker:refIdOf(previousValue)
    if previousRefId ~= nil and previousRefId ~= refId then
        if operation & Decoder.kDelete ~= Decoder.kDelete then
            tracker:removeRef(previousRefId)
        end
        if changes ~= nil then
            previousValue:forEachWire(function(child, key)
                changes[#changes + 1] = {ref = previousValue, refId = previousRefId, op = Decoder.kDelete, key = key, previousValue = child}
            end)
        end
    end

    tracker:addRef(refId, value, value ~= previousValue or operation == Decoder.kDeleteAndAdd)
    return value
end

function Decoder:decodeSchemaOperation(ref, reader, changes)
    local first = reader:readUint8()
    local operation = (first >> 6) << 6
    local index = operation == 0 and first or first % operation
    local field = SchemaType.of(ref).fields[index]
    if field == nil then
        return Decoder.kMismatch
    end

    local previousValue = ref[field.name]
    local value = self:decodeValue(operation, ref, index, previousValue, field.type, reader, changes)
    if value ~= nil then
        ref[field.name] = value
    end
    if previousValue ~= value and changes ~= nil then
        changes[#changes + 1] = {ref = ref, refId = self.currentRefId, op = operation, field = field.name, value = value, previousValue = previousValue}
    end
end

function Decoder:decodeKeyValueOperation(ref, reader, changes)
    local operation = reader:readUint8()
    if operation == Decoder.kClear then
        self:removeChildRefs(ref, changes)
        ref:clear()
        return
    end

    local index = Decoder.readIndex(reader)
    local key
    if operation & Decoder.kAdd == Decoder.kAdd then
        if ref.kind == 'map' then
            key = reader:readString()
            ref:setIndex(index, key)
        else
            key = index
        end
    else
        key = ref:getIndex(index)
        -- The server also deletes an item that it added and removed between two patches, which the client never heard of.
        if key == nil and operation == Decoder.kDelete then
            return nil
        elseif key == nil then
            return Decoder.kMismatch
        end
    end

    local previousValue = ref:getByIndex(index)
    local value = self:decodeValue(operation, ref, index, previousValue, ref.childType, reader, changes)
    if self.resyncVisited ~= nil then
        self:resyncTouchEntry(ref, operation, key, previousValue, value, changes)
    end
    if value ~= nil then
        ref:setItem(key, value)
    end
    if previousValue ~= value and changes ~= nil then
        changes[#changes + 1] = {ref = ref, refId = self.currentRefId, op = operation, key = key, value = value, previousValue = previousValue}
    end
end

function Decoder:decodeArrayOperation(ref, reader, changes)
    local operation = reader:readUint8()
    if operation == Decoder.kClear then
        self:removeChildRefs(ref, changes)
        ref:clear()
        return
    elseif operation == Decoder.kReverse then
        ref:reverse()
        return
    elseif operation == Decoder.kDeleteByRefId then
        self:deleteArrayItemByRefId(ref, reader, changes)
        return
    end

    local index
    if operation == Decoder.kAddByRefId then
        local item = self.tracker.refs[Decoder.readIndex(reader)]
        index = item ~= nil and ref:findIndex(item) or ref.count
    else
        index = Decoder.readIndex(reader)
        if index > ref.count + Decoder.kMaxArrayGap then
            Reader.fail(string.format('An item of an array of the state lands more than %d places past its end.', Decoder.kMaxArrayGap))
        end
    end

    local previousValue = ref:getByIndex(index)
    local value = self:decodeValue(operation, ref, index, previousValue, ref.childType, reader, changes)
    if self.resyncVisited ~= nil then
        self:resyncTouchEntry(ref, operation, index, previousValue, value, changes)
    end
    if value ~= nil and value ~= previousValue then
        local insert = operation == Decoder.kAdd and self.resyncVisited == nil
        ref:setAt(index, value, insert, operation == Decoder.kDeleteAndMove)
    end
    if previousValue ~= value and changes ~= nil then
        changes[#changes + 1] = {ref = ref, refId = self.currentRefId, op = operation, key = index, value = value, previousValue = previousValue}
    end
end

-- Deletes the item of an array that a reference ID names, which an array whose items a view filters sends, and counts one place less that holds it even when this array lacks it.
function Decoder:deleteArrayItemByRefId(ref, reader, changes)
    local refId = Decoder.readIndex(reader)
    local previousValue = self.tracker.refs[refId]
    if previousValue == nil then
        return
    end
    self.tracker:removeRef(refId)
    local index = ref:findIndex(previousValue)
    if index == nil then
        return
    end
    ref:deleteByIndex(index)
    if changes ~= nil then
        changes[#changes + 1] = {ref = ref, refId = self.currentRefId, op = Decoder.kDelete, key = index, previousValue = previousValue}
    end
end

-- Tells the listeners that every item of a collection leaves, before the collection clears, and counts one place less that holds each structure among them.
function Decoder:removeChildRefs(ref, changes)
    local tracker = self.tracker
    local refId = tracker:refIdOf(ref)
    local holdsStructures = ref.childType.kind == 'schema'
    ref:forEachWire(function(value, key)
        if changes ~= nil then
            changes[#changes + 1] = {ref = ref, refId = refId, op = Decoder.kDelete, key = key, previousValue = value}
        end
        if holdsStructures then
            local childRefId = tracker:refIdOf(value)
            if childRefId ~= nil then
                tracker:removeRef(childRefId)
            end
        end
    end)
end

function Decoder:resyncMarkPresent(refId)
    if self.resyncVisited[refId] == nil then
        self.resyncVisited[refId] = {}
    end
end

-- Records that a snapshot holds the item `identity` of the current collection, and releases the item that a different one replaced while the client was away.
function Decoder:resyncTouchEntry(ref, operation, identity, previousValue, value, changes)
    local visited = self.resyncVisited[self.currentRefId]
    if visited == nil then
        visited = {}
        self.resyncVisited[self.currentRefId] = visited
    end
    visited[identity] = true
    if previousValue == nil or operation ~= Decoder.kAdd or previousValue == value then
        return
    end
    local previousRefId = self.tracker:refIdOf(previousValue)
    if previousRefId == nil then
        return
    end
    self.tracker:removeRef(previousRefId)
    if changes ~= nil then
        changes[#changes + 1] = {ref = ref, refId = self.currentRefId, op = Decoder.kDelete, key = identity, previousValue = previousValue}
    end
end

-- Removes every item of a collection that the snapshot did not hold, walking the state from its root. A snapshot that was damaged removes nothing, since it may lack items that still exist.
function Decoder:resyncSweep(changes)
    if self.resyncDamaged then
        log.warning('A snapshot of the state of the Colyseus room was damaged, so items that the room removed while the client was away may stay until the next snapshot.')
        return
    end
    self:sweepSchema(self.state, {}, changes)
end

function Decoder:sweepSchema(ref, seen, changes)
    local refId = self.tracker:refIdOf(ref)
    if refId == nil or seen[refId] then
        return
    end
    seen[refId] = true
    for _, field in ipairs(SchemaType.of(ref).refFields) do
        local value = ref[field.name]
        if value ~= nil then
            if field.type.kind == 'schema' then
                self:sweepSchema(value, seen, changes)
            else
                self:sweepCollection(value, seen, changes)
            end
        end
    end
end

function Decoder:sweepCollection(collection, seen, changes)
    local tracker = self.tracker
    local refId = tracker:refIdOf(collection)
    if refId == nil or seen[refId] then
        return
    end
    seen[refId] = true
    local visited = self.resyncVisited[refId]
    if visited == nil then
        return
    end
    collection:resyncPrune(visited, function(value, identity)
        if changes ~= nil then
            changes[#changes + 1] = {ref = collection, refId = refId, op = Decoder.kDelete, key = identity, previousValue = value}
        end
        local childRefId = tracker:refIdOf(value)
        if childRefId ~= nil then
            tracker:removeRef(childRefId)
        end
    end, function(value)
        if SchemaType.of(value) ~= nil then
            self:sweepSchema(value, seen, changes)
        end
    end)
end

return Decoder
