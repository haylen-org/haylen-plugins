-- A channel of events that the client shows at once, such as the sound of a shot, before the server confirms them. Each event waits under its key until the server confirms it, by a call of `confirm` or by its `confirmOn`, or rejects it. An event that the app predicts outside a step waits for a time that grows with the round trip, and an event that a step of a rollback predicts waits until the server processed its input and some steps more, so a lost event takes back what showed through the option `onReject`.
local log = require('haylen.log')
local RoomClock = require('colyseus.room-clock')
local RollbackController = require('colyseus.predict.rollback-controller')

local PredictedEventChannel = {}

PredictedEventChannel.kDefaultGraceTicks = 10
PredictedEventChannel.kSingletonKey = 0
PredictedEventChannel.kMinimumTtl = 600

function PredictedEventChannel.__index(self, key)
    if key == 'pendingCount' then
        return #rawget(self, 'order')
    end
    return PredictedEventChannel[key]
end

-- Makes a channel from the options of `predict:defineEvent`, with the clock of the prediction or `nil`.
function PredictedEventChannel.new(options, clock)
    local channel = setmetatable({
        clock = clock,
        uniqueBy = options.uniqueBy,
        ttlMs = options.ttlMs,
        cooldownMs = options.cooldownMs,
        graceTicks = options.graceTicks or PredictedEventChannel.kDefaultGraceTicks,
        label = options.label,
        entries = {},
        order = {},
        cooldownUntil = nil,
        warnedReplay = false,
        listeners = {},
        dead = false,
        hooks = {predict = options.onPredict, confirm = options.onConfirm, reject = options.onReject, unpredicted = options.onUnpredicted},
    }, PredictedEventChannel)
    return channel
end

function PredictedEventChannel:now()
    local clock = self.clock
    return clock ~= nil and clock:serverNow() or RoomClock.now()
end

-- Shows an event at once, unless an event with its key waits already, the cooldown runs or a rollback replays.
function PredictedEventChannel:predict(payload)
    if RollbackController.replayDepth > 0 then
        if not self.warnedReplay then
            self.warnedReplay = true
            log.warning(string.format('The channel of events%s was predicted during the replay of a rollback, which ignores it. Inside a step, predict with "ctx:predict(channel, payload)".', self.label and (' "' .. self.label .. '"') or ''))
        end
        return
    end
    self:add(-1, payload, nil)
end

-- Takes an event that the live step of the input `seq` predicted, which waits until the input processed the input and the steps of the grace.
function PredictedEventChannel:predictFromSim(seq, payload, input)
    self:add(seq, payload, input)
end

function PredictedEventChannel:keyOf(payload)
    if self.uniqueBy ~= nil then
        local key = self.uniqueBy(payload)
        if key == nil then
            error('The function "uniqueBy" of a channel of events returned no key for an event.', 0)
        end
        return key
    end
    if type(payload) == 'string' or type(payload) == 'number' then
        return payload
    end
    return PredictedEventChannel.kSingletonKey
end

function PredictedEventChannel:add(seq, payload, input)
    local key = self:keyOf(payload)
    if self.entries[key] ~= nil then
        return
    end
    local now = self:now()
    if self.cooldownMs ~= nil then
        if self.cooldownUntil ~= nil and now < self.cooldownUntil then
            return
        end
        self.cooldownUntil = now + self.cooldownMs
    end
    self.entries[key] = {key = key, payload = payload, seq = seq, input = input, time = now}
    self.order[#self.order + 1] = key
    self:notify('predict', payload)
end

-- Returns whether an event with the key waits, or any event without a key.
function PredictedEventChannel:has(key)
    if key == nil then
        return #self.order > 0
    end
    return self.entries[key] ~= nil
end

function PredictedEventChannel:remove(key)
    local entry = self.entries[key]
    self.entries[key] = nil
    for index, waiting in ipairs(self.order) do
        if waiting == key then
            table.remove(self.order, index)
            break
        end
    end
    return entry
end

-- Returns the keys that a confirmation or a rejection settles: the key, or every waiting key without one.
function PredictedEventChannel:settleKeys(key)
    if key ~= nil then
        return {key}
    end
    return table.move(self.order, 1, #self.order, 1, {})
end

-- Confirms the event of the key, or every waiting event without one, and returns how many it confirmed. A confirmation of nothing tells the listeners of `unpredicted`, such as for an event that the client did not show.
function PredictedEventChannel:confirm(key)
    local count = 0
    for _, settled in ipairs(self:settleKeys(key)) do
        local entry = self:remove(settled)
        if entry ~= nil then
            count = count + 1
            self:notify('confirm', entry.payload)
        end
    end
    if count == 0 then
        self:notify('unpredicted', key)
    end
    return count
end

-- Rejects the event of the key, or every waiting event without one, tells the listeners of `reject` and returns how many it rejected.
function PredictedEventChannel:reject(key)
    local count = 0
    for _, settled in ipairs(self:settleKeys(key)) do
        local entry = self:remove(settled)
        if entry ~= nil then
            count = count + 1
            self:notify('reject', entry.payload)
        end
    end
    return count
end

-- Forgets every waiting event without telling anyone.
function PredictedEventChannel:clear()
    self.entries = {}
    self.order = {}
end

-- Rejects the events of a step whose input the server processed some steps ago, and the other events that waited longer than their time.
function PredictedEventChannel:prune()
    if #self.order == 0 then
        return
    end
    local now = self:now()
    local ttl = self:ttl()
    for _, key in ipairs(self:settleKeys(nil)) do
        local entry = self.entries[key]
        if entry ~= nil then
            local expired
            if entry.input ~= nil then
                expired = entry.input.lastProcessed >= entry.seq + self.graceTicks
            else
                expired = now - entry.time > ttl
            end
            if expired then
                self:reject(key)
            end
        end
    end
end

function PredictedEventChannel:ttl()
    local ttl = self.ttlMs
    if type(ttl) == 'number' then
        return ttl
    end
    local rtt = self.clock ~= nil and self.clock:smoothedRtt() or 0
    if ttl ~= nil then
        return ttl(rtt)
    end
    return math.max(rtt * 2, PredictedEventChannel.kMinimumTtl)
end

-- Calls the hook of the options of the channel for `name`, such as `onPredict` for `predict`, when it has one.
function PredictedEventChannel:notify(name, ...)
    local hook = self.hooks[name]
    if hook ~= nil then
        hook(...)
    end
end

-- Stops the channel and its `confirmOn`, and forgets every waiting event.
function PredictedEventChannel:dispose()
    if self.dead then
        return
    end
    self.dead = true
    for _, listener in ipairs(self.listeners) do
        listener:disconnect()
    end
    self.listeners = {}
    self:clear()
end

return PredictedEventChannel
