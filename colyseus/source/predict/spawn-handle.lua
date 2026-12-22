-- What `spawns:spawn` returns: the `id` of the spawn, the `predicted` table that the app shows until the server adds its item, and the `data` of the spawn. Its method `cancel()` forgets a spawn that still waits, and `accept()` keeps it past its time to live, for a spawn that the server accepted but adds later.
local SpawnHandle = {}
SpawnHandle.__index = SpawnHandle

function SpawnHandle.new(spawns, entry)
    return setmetatable({spawns = spawns, id = entry.id, predicted = entry.predicted, data = entry.data}, SpawnHandle)
end

function SpawnHandle:cancel()
    local entry = self.spawns.byId[self.id]
    if entry ~= nil and entry.state == 'pending' then
        self.spawns:removeEntry(entry)
    end
end

function SpawnHandle:accept()
    local entry = self.spawns.byId[self.id]
    if entry ~= nil then
        entry.accepted = true
    end
end

return SpawnHandle
