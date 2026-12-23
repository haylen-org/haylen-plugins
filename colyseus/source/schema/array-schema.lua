-- An array of the state, `ArraySchema` on the server. Its items count from 1 as every Lua sequence does, while the wire counts from 0, so the decoder adds 1 to every index it hands a script. It reads like a sequence: `#array` and the property `length` count its items, `array[index]` and `array:get(index)` return one, `array:entries()` walks them in order and `array:indexOf(value)` finds one.
local ArraySchema = {}

ArraySchema.kind = 'array'

-- The mark of a slot that a deletion emptied until the end of the structure closes the gap, since an item may be `false`.
ArraySchema.kHole = setmetatable({}, {__name = 'colyseus.ArraySchema.hole'})

function ArraySchema.__index(self, key)
    if math.type(key) == 'integer' then
        return ArraySchema.get(self, key)
    elseif key == 'length' then
        return rawget(self, 'count')
    end
    return ArraySchema[key]
end

function ArraySchema.__len(self)
    return self.count
end

function ArraySchema.new(childType)
    return setmetatable({childType = childType, items = {}, count = 0, needsCompaction = false}, ArraySchema)
end

function ArraySchema:get(index)
    local value = self.items[index]
    if value == ArraySchema.kHole then
        return nil
    end
    return value
end

-- Returns an iterator of the positions and items of the array, from 1.
function ArraySchema:entries()
    local position = 0
    return function()
        while position < self.count do
            position = position + 1
            local value = self.items[position]
            if value ~= ArraySchema.kHole then
                return position, value
            end
        end
        return nil
    end
end

-- Returns the position of the first item equal to `value`, or `nil`.
function ArraySchema:indexOf(value)
    for position = 1, self.count do
        if self.items[position] == value then
            return position
        end
    end
    return nil
end

function ArraySchema:publicKey(index)
    return index + 1
end

function ArraySchema:getByIndex(index)
    return self:get(index + 1)
end

function ArraySchema:findIndex(value)
    local position = self:indexOf(value)
    return position and position - 1
end

-- Stores an item at an index of the wire. An addition at a taken index inserts the item there and moves the items after it, a deletion that moves the item after it closes the gap first, and an item past the end leaves holes that the end of the structure closes.
function ArraySchema:setAt(index, value, insert, deleteAndMove)
    local position = index + 1
    local occupied = self.items[position]
    if insert and occupied ~= nil and occupied ~= ArraySchema.kHole then
        table.insert(self.items, position, value)
        self.count = self.count + 1
        return
    end
    if deleteAndMove and position <= self.count then
        table.remove(self.items, position)
        self.count = self.count - 1
    end
    if position > self.count + 1 then
        self.needsCompaction = true
        for gap = self.count + 1, position - 1 do
            self.items[gap] = ArraySchema.kHole
        end
    end
    self.items[position] = value
    if position > self.count then
        self.count = position
    end
end

function ArraySchema:deleteByIndex(index)
    local position = index + 1
    if position <= self.count then
        self.items[position] = ArraySchema.kHole
        self.needsCompaction = true
    end
end

-- Closes the gaps that deletions and additions past the end left, once a structure of a message is decoded.
function ArraySchema:onDecodeEnd()
    if not self.needsCompaction then
        return
    end
    self.needsCompaction = false
    local items = {}
    for position = 1, self.count do
        local value = self.items[position]
        if value ~= ArraySchema.kHole then
            items[#items + 1] = value
        end
    end
    self.items = items
    self.count = #items
end

function ArraySchema:reverse()
    local items = self.items
    local low, high = 1, self.count
    while low < high do
        items[low], items[high] = items[high], items[low]
        low = low + 1
        high = high - 1
    end
end

function ArraySchema:clear()
    self.items = {}
    self.count = 0
    self.needsCompaction = false
end

-- Calls `fn(value, index)` with every item and its index on the wire.
function ArraySchema:forEachWire(fn)
    for position = 1, self.count do
        local value = self.items[position]
        if value ~= ArraySchema.kHole then
            fn(value, position - 1)
        end
    end
end

-- Removes the items that a full snapshot did not visit, calling `prune(value, index)` for each and `keep(value)` for the others.
function ArraySchema:resyncPrune(visited, prune, keep)
    local removed = false
    for position = 1, self.count do
        local value = self.items[position]
        if value == ArraySchema.kHole then
            removed = true
        elseif visited[position - 1] then
            keep(value)
        else
            removed = true
            prune(value, position - 1)
            self:deleteByIndex(position - 1)
        end
    end
    if removed then
        self:onDecodeEnd()
    end
end

return ArraySchema
