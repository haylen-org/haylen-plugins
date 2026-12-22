-- The snapshots of one player of the tests, with the functions of `haylen.snapshots`, since the snapshots of the engine belong to the one simulation of an app and the tests play every player in one app. A store copies the table of the state of each step and hashes it with FNV-1a in a fixed order of its keys, and it keeps the last hash of every step it saved, which the tests compare after the match.
local Store = {}
Store.__index = Store

Store.kOffset = -3750763034362895579
Store.kPrime = 1099511628211

function Store.new(name, state)
    local self = setmetatable({name = name, state = state, copies = {}, log = {}, simulating = false, resimulating = false}, Store)
    self.functions = {
        save = function(step) return self:save(step) end,
        restore = function(step) self:restore(step) end,
        discard = function(before) self:discard(before) end,
        hashes = function(step) return self:hashes(step) end,
        setSimulating = function(value) self.simulating = value end,
        setResimulating = function(value) self.resimulating = value end,
    }
    return self
end

function Store.copy(value)
    if type(value) ~= 'table' then
        return value
    end
    local copy = {}
    for key, item in pairs(value) do
        copy[key] = Store.copy(item)
    end
    return copy
end

-- Writes the values of `source` into the tables of `target`, so the code that holds a table of the state keeps it.
function Store.copyInto(target, source)
    for key, item in pairs(source) do
        if type(item) == 'table' then
            Store.copyInto(target[key], item)
        else
            target[key] = item
        end
    end
end

function Store.sortedKeys(value)
    local keys = {}
    for key in pairs(value) do
        keys[#keys + 1] = key
    end
    table.sort(keys, function(left, right) return tostring(left) < tostring(right) end)
    return keys
end

function Store.mix(hash, text)
    for index = 1, #text do
        hash = (hash ~ string.byte(text, index)) * Store.kPrime
    end
    return hash
end

function Store.hashOf(value, hash)
    hash = hash or Store.kOffset
    if type(value) ~= 'table' then
        return Store.mix(hash, tostring(value) .. ';')
    end
    for _, key in ipairs(Store.sortedKeys(value)) do
        hash = Store.mix(hash, tostring(key) .. '=')
        hash = Store.hashOf(value[key], hash)
    end
    return Store.mix(hash, '}')
end

function Store:save(step)
    self.copies[step] = Store.copy(self.state)
    local hash = Store.hashOf(self.state)
    self.log[step] = hash
    return hash
end

function Store:restore(step)
    local copy = self.copies[step]
    if copy == nil then
        error('The store of the tests keeps no state of the step ' .. step .. '.')
    end
    Store.copyInto(self.state, copy)
end

function Store:discard(before)
    for _, step in ipairs(Store.sortedKeys(self.copies)) do
        if step < before then
            self.copies[step] = nil
        end
    end
end

function Store:hashes(step)
    if self.copies[step] == nil then
        error('The store of the tests keeps no state of the step ' .. step .. '.')
    end
    return {{name = self.name, hash = self.log[step]}}
end

return Store
