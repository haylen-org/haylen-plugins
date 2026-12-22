-- The items of a map or a keyed collection in the order they were added, with the key of each item linked to the next one, so adding, finding and removing an item takes the same time at any size.
local OrderedItems = {}
OrderedItems.__index = OrderedItems

function OrderedItems.new()
    return setmetatable({values = {}, nextKey = {}, previousKey = {}, first = nil, last = nil, size = 0}, OrderedItems)
end

function OrderedItems:get(key)
    return self.values[key]
end

function OrderedItems:has(key)
    return self.values[key] ~= nil
end

-- Sets the value of a key, which keeps its place when the key is already there and goes last otherwise.
function OrderedItems:set(key, value)
    if self.values[key] == nil then
        self.size = self.size + 1
        if self.last == nil then
            self.first = key
        else
            self.nextKey[self.last] = key
            self.previousKey[key] = self.last
        end
        self.last = key
    end
    self.values[key] = value
end

function OrderedItems:delete(key)
    if self.values[key] == nil then
        return
    end
    local previous = self.previousKey[key]
    local following = self.nextKey[key]
    if previous == nil then
        self.first = following
    else
        self.nextKey[previous] = following
    end
    if following == nil then
        self.last = previous
    else
        self.previousKey[following] = previous
    end
    self.values[key] = nil
    self.nextKey[key] = nil
    self.previousKey[key] = nil
    self.size = self.size - 1
end

function OrderedItems:clear()
    self.values = {}
    self.nextKey = {}
    self.previousKey = {}
    self.first = nil
    self.last = nil
    self.size = 0
end

-- Returns an iterator of the keys and values in their order, which a loop may use while it removes the item it is on.
function OrderedItems:iterate()
    local following = self.first
    return function()
        local key = following
        if key == nil then
            return nil
        end
        following = self.nextKey[key]
        return key, self.values[key]
    end
end

return OrderedItems
