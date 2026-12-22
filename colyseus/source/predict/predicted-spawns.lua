-- The spawns that the client shows at once, such as a bullet that the player fires, before the server adds their items to a collection. Each spawn waits as a predicted table that the `step` of the app moves, until the server adds an item that it matches, the oldest one by default or the one that `correlate` picks, which confirms it, or until its time to live runs out, which rejects it. Every item of the collection is an entry, with the predicted table of its spawn while one matched it.
local signal = require('haylen.signal')
local RoomClock = require('colyseus.room-clock')
local SpawnHandle = require('colyseus.predict.spawn-handle')

local PredictedSpawns = {}

PredictedSpawns.kMinimumTtl = 600
PredictedSpawns.kListenOptions = {owner = true}

function PredictedSpawns.__index(self, key)
    if key == 'size' then
        return #rawget(self, 'list')
    end
    return PredictedSpawns[key]
end

-- Makes the spawns from the options of `predict:addSpawns`, with the clock of the prediction or `nil`.
function PredictedSpawns.new(options, clock)
    return setmetatable({
        clock = clock,
        owned = options.owned,
        correlate = options.correlate or 'fifo',
        spawnTime = options.spawnTime,
        step = options.step,
        ttlPolicy = options.ttl,
        makeData = options.data,
        list = {},
        byId = {},
        byServer = {},
        nextId = 1,
        lastTickAt = nil,
        reader = nil,
        listeners = {},
        destroyed = false,
        rejectSignal = signal.newSignal(),
    }, PredictedSpawns)
end

function PredictedSpawns:now()
    local clock = self.clock
    return clock ~= nil and clock:serverNow() or RoomClock.now()
end

function PredictedSpawns:newEntry(server, predicted, state, time)
    local entry = {id = self.nextId, server = server, predicted = predicted, state = state, time = time, leadMs = 0, accepted = false, data = nil}
    self.nextId = self.nextId + 1
    if self.makeData ~= nil then
        entry.data = self.makeData()
    end
    self.byId[entry.id] = entry
    self.list[#self.list + 1] = entry
    return entry
end

function PredictedSpawns:removeEntry(entry)
    self.byId[entry.id] = nil
    if entry.server ~= nil then
        self.byServer[entry.server] = nil
    end
    for index, listed in ipairs(self.list) do
        if listed == entry then
            table.remove(self.list, index)
            break
        end
    end
end

-- Shows a spawn at once with the table `predicted` and returns its `SpawnHandle`.
function PredictedSpawns:spawn(predicted)
    if self.destroyed then
        error('The spawns were destroyed, so "spawns:spawn" cannot run.', 2)
    end
    if type(predicted) ~= 'table' then
        error(string.format('The method "spawns:spawn" takes the predicted table of the spawn, not a %s.', type(predicted)), 2)
    end
    return SpawnHandle.new(self, self:newEntry(nil, predicted, 'pending', self:now()))
end

-- Takes an item that the collection added, which confirms the spawn that it matches, or becomes an entry of its own.
function PredictedSpawns:handleAdd(server)
    if self.byServer[server] ~= nil then
        return
    end
    local matched = nil
    if self.owned == nil or self.owned(server) then
        matched = self:takeMatch(server)
    end
    if matched == nil then
        self.byServer[server] = self:newEntry(server, nil, 'confirmed', nil)
        return
    end
    matched.server = server
    matched.state = 'confirmed'
    if self.spawnTime ~= nil then
        matched.leadMs = self.spawnTime(server) - matched.time
    end
    self.byServer[server] = matched
end

function PredictedSpawns:handleRemove(server)
    local entry = self.byServer[server]
    if entry ~= nil then
        self:removeEntry(entry)
    end
end

function PredictedSpawns:takeMatch(server)
    local correlate = self.correlate
    for _, entry in ipairs(self.list) do
        if entry.state == 'pending' and (correlate == 'fifo' or correlate(entry.predicted, server)) then
            return entry
        end
    end
    return nil
end

-- Moves every waiting spawn by the time since the last frame, on the time of the server when a clock is there.
function PredictedSpawns:tick(now)
    local time = self.clock ~= nil and self.clock:serverNow() or now
    local step = self.step
    if step ~= nil and self.lastTickAt ~= nil then
        local dt = math.max(0, (time - self.lastTickAt) / 1000)
        if dt > 0 then
            for _, entry in ipairs(table.move(self.list, 1, #self.list, 1, {})) do
                if entry.state == 'pending' and self.byId[entry.id] == entry then
                    step(entry.predicted, dt)
                end
            end
        end
    end
    self.lastTickAt = time
end

-- Rejects every waiting spawn past its time to live that no `accept` kept.
function PredictedSpawns:prune()
    if #self.list == 0 then
        return
    end
    local now = self:now()
    local rtt = self.clock ~= nil and self.clock:smoothedRtt() or 0
    local ttl = self.ttlPolicy ~= nil and self.ttlPolicy(rtt) or math.max(rtt * 2, PredictedSpawns.kMinimumTtl)
    for _, entry in ipairs(table.move(self.list, 1, #self.list, 1, {})) do
        if entry.state == 'pending' and not entry.accepted and now - entry.time > ttl then
            self:removeEntry(entry)
            self.rejectSignal:emit(entry.predicted, entry.id)
        end
    end
end

-- Returns an iterator of the entries in the order of their ids, as `for _, entry in spawns:entries() do`.
function PredictedSpawns:entries()
    return ipairs(table.move(self.list, 1, #self.list, 1, {}))
end

-- Returns the entry of an item of the collection, or `nil`.
function PredictedSpawns:entryFor(server)
    return self.byServer[server]
end

-- Returns a number of an entry: the field of its item, through the prediction when the spawns reckon their items, or the field of its predicted table while it waits.
function PredictedSpawns:value(entry, field)
    if entry.server ~= nil then
        if self.reader ~= nil then
            return self.reader(entry.server, field)
        end
        return entry.server[field]
    end
    return entry.predicted[field]
end

-- Returns whether the spawn or the entry of the id still exists.
function PredictedSpawns:alive(id)
    return self.byId[id] ~= nil
end

-- Forgets every entry without telling anyone.
function PredictedSpawns:clear()
    self.list = {}
    self.byId = {}
    self.byServer = {}
end

-- Listens to `reject`, which calls `listener(predicted, id)` for a spawn whose time to live ran out, and returns its `Connection`.
function PredictedSpawns:on(event, listener, options)
    if event ~= 'reject' then
        error(string.format('The spawns have no event "%s". Their event is "reject".', tostring(event)), 2)
    end
    if type(listener) ~= 'function' then
        error(string.format('The listener of "spawns:on" is a function, not a %s.', type(listener)), 2)
    end
    if options ~= nil and type(options) ~= 'table' then
        error(string.format('The options of "spawns:on" are a table, not a %s.', type(options)), 2)
    end
    for key in pairs(options or {}) do
        if not PredictedSpawns.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    return self.rejectSignal:connect(listener, {owner = options and options.owner})
end

-- Stops following the collection and forgets every entry.
function PredictedSpawns:destroy()
    if self.destroyed then
        return
    end
    self.destroyed = true
    for _, listener in ipairs(self.listeners) do
        listener:disconnect()
    end
    self.listeners = {}
    self:clear()
    self.rejectSignal:clear()
end

return PredictedSpawns
