-- A map of the state, `MapSchema` on the server, whose keys are strings and whose items keep the order they were added in. It reads with the property `size`, `map:get(key)`, `map:has(key)` and `map:entries()`, which walks the keys and items in order. The wire names an item by an index, which the decoder keeps next to its key.
local OrderedItems = require('colyseus.schema.ordered-items')

local MapSchema = {}

MapSchema.kind = 'map'

function MapSchema.__index(self, key)
    if key == 'size' then
        return rawget(self, 'store').size
    end
    return MapSchema[key]
end

function MapSchema.new(childType)
    return setmetatable({childType = childType, store = OrderedItems.new(), keyByIndex = {}, indexByKey = {}}, MapSchema)
end

function MapSchema:get(key)
    return self.store:get(key)
end

function MapSchema:has(key)
    return self.store:has(key)
end

-- Returns an iterator of the keys and items of the map in the order they were added.
function MapSchema:entries()
    return self.store:iterate()
end

function MapSchema:publicKey(key)
    return key
end

function MapSchema:setIndex(index, key)
    self.keyByIndex[index] = key
    self.indexByKey[key] = index
end

function MapSchema:getIndex(index)
    return self.keyByIndex[index]
end

function MapSchema:getByIndex(index)
    local key = self.keyByIndex[index]
    if key == nil then
        return nil
    end
    return self.store:get(key)
end

function MapSchema:setItem(key, value)
    self.store:set(key, value)
end

function MapSchema:deleteByIndex(index)
    local key = self.keyByIndex[index]
    if key ~= nil then
        self.store:delete(key)
        self.keyByIndex[index] = nil
    end
end

function MapSchema:clear()
    self.store:clear()
    self.keyByIndex = {}
    self.indexByKey = {}
end

-- Calls `fn(value, key)` with every item and its key.
function MapSchema:forEachWire(fn)
    for key, value in self.store:iterate() do
        fn(value, key)
    end
end

-- Removes the items whose keys a full snapshot did not visit, calling `prune(value, key)` for each and `keep(value)` for the others.
function MapSchema:resyncPrune(visited, prune, keep)
    local deleted = nil
    for key, value in self.store:iterate() do
        if visited[key] then
            keep(value)
        else
            deleted = deleted or {}
            deleted[key] = true
            prune(value, key)
            self.store:delete(key)
            self.indexByKey[key] = nil
        end
    end
    if deleted == nil then
        return
    end
    for index, key in pairs(self.keyByIndex) do
        if deleted[key] then
            self.keyByIndex[index] = nil
        end
    end
end

return MapSchema
