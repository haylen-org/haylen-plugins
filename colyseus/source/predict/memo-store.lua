-- The values that `ctx:memo` computed in the live step of each input, which a replay of the input reads back instead of computing them again, such as a random number or a value that only the live step knows.
local Diagnostics = require('colyseus.predict.diagnostics')

local MemoStore = {}
MemoStore.__index = MemoStore

function MemoStore.new(diagnostics)
    return setmetatable({byTick = {}, diagnostics = diagnostics, seenTick = -1, seenKeys = {}, warnedKeys = {}}, MemoStore)
end

-- Returns the value that `compute()` returns in the live step `tick`, which it keeps unless it is `nil`, and the kept value in a replay.
function MemoStore:run(tick, replay, key, compute)
    if replay then
        local values = self.byTick[tick]
        return values and values[key]
    end
    if self.diagnostics then
        if tick ~= self.seenTick then
            self.seenTick = tick
            self.seenKeys = {}
        elseif self.seenKeys[key] and not self.warnedKeys[key] then
            self.warnedKeys[key] = true
            Diagnostics.warnMemoCollision(tick, key)
        end
        self.seenKeys[key] = true
    end
    local value = compute()
    if value ~= nil then
        local values = self.byTick[tick]
        if values == nil then
            values = {}
            self.byTick[tick] = values
        end
        values[key] = value
    end
    return value
end

-- Forgets the values of the inputs up to `acked`, which never replay again.
function MemoStore:prune(acked)
    for tick in pairs(self.byTick) do
        if tick <= acked then
            self.byTick[tick] = nil
        end
    end
end

function MemoStore:clear()
    self.byTick = {}
    self.seenTick = -1
    self.seenKeys = {}
end

return MemoStore
