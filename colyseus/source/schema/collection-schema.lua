-- A set, a collection or a stream of the state, `SetSchema`, `CollectionSchema` and `StreamSchema` on the server, whose items the wire names by an index that stays with the item. The key that a script sees is that index plus 1. It reads with the property `size`, `collection:has(value)` and `collection:entries()`, which walks the keys and items in the order they were added.
local OrderedItems = require('colyseus.schema.ordered-items')

local CollectionSchema = {}

function CollectionSchema.__index(self, key)
    if key == 'size' then
        return rawget(self, 'store').size
    end
    return CollectionSchema[key]
end

-- Makes a collection of the kind `'set'`, `'collection'` or `'stream'`.
function CollectionSchema.new(kind, childType)
    return setmetatable({kind = kind, childType = childType, store = OrderedItems.new()}, CollectionSchema)
end

function CollectionSchema:has(value)
    for _, item in self.store:iterate() do
        if item == value then
            return true
        end
    end
    return false
end

-- Returns an iterator of the keys and items in the order they were added.
function CollectionSchema:entries()
    local iterate = self.store:iterate()
    return function()
        local index, value = iterate()
        if index == nil then
            return nil
        end
        return index + 1, value
    end
end

function CollectionSchema:publicKey(index)
    return index + 1
end

function CollectionSchema:getIndex(index)
    return index
end

function CollectionSchema:getByIndex(index)
    return self.store:get(index)
end

-- Stores an item at an index that holds none, since the wire may add an item twice.
function CollectionSchema:setItem(index, value)
    if not self.store:has(index) then
        self.store:set(index, value)
    end
end

function CollectionSchema:deleteByIndex(index)
    self.store:delete(index)
end

function CollectionSchema:clear()
    self.store:clear()
end

-- Calls `fn(value, index)` with every item and its index on the wire.
function CollectionSchema:forEachWire(fn)
    for index, value in self.store:iterate() do
        fn(value, index)
    end
end

-- Removes the items that a full snapshot did not visit, calling `prune(value, index)` for each and `keep(value)` for the others. A stream keeps every item, since a snapshot never carries the items of a stream.
function CollectionSchema:resyncPrune(visited, prune, keep)
    if self.kind == 'stream' then
        return
    end
    for index, value in self.store:iterate() do
        if visited[index] then
            keep(value)
        else
            prune(value, index)
            self.store:delete(index)
        end
    end
end

return CollectionSchema
