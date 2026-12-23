-- The snapshots of one player of the tests, with the functions of `haylen.snapshots`, since the snapshots of the engine belong to the one simulation of an app and the tests play every player in one app. A store copies the table of the state of each step.
local Store = {}
Store.__index = Store

function Store.new(state)
    local self = setmetatable({state = state, copies = {}, resimulating = false}, Store)
    self.functions = {
        save = function(step) self.copies[step] = Store.copy(self.state) end,
        restore = function(step) self:restore(step) end,
        discard = function(before) self:discard(before) end,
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

function Store:restore(step)
    if self.copies[step] == nil then
        error('The store of the tests keeps no state of the step ' .. step .. '.')
    end
    Store.copyInto(self.state, self.copies[step])
end

function Store:discard(before)
    for step in pairs(self.copies) do
        if step < before then
            self.copies[step] = nil
        end
    end
end

return Store
