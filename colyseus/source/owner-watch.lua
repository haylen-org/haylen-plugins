-- Calls a function once an owner of Haylen ends, such as a scene that unloads, unless the watch was released first. It lets a client and a room end with their owners while they keep the signatures of the official SDK.
local async = require('async')
local haylen = require('haylen')

local OwnerWatch = {}
OwnerWatch.__index = OwnerWatch

-- Watches `owner`, or the default owner of Haylen when it is nil, and calls `ended()` once it ends before the watch is released.
function OwnerWatch.new(owner, ended)
    local released, settle = async.deferred()
    local watch = setmetatable({settle = settle, released = false}, OwnerWatch)
    local task = haylen.spawn(function()
        released:await()
    end, {owner = owner})
    async.spawn(function()
        local done = task.promise:await()
        if not done and not watch.released then
            watch.released = true
            ended()
        end
    end)
    return watch
end

-- Stops the watch, so the end of the owner calls nothing any longer.
function OwnerWatch:release()
    if self.released then
        return
    end
    self.released = true
    self.settle(true)
end

return OwnerWatch
