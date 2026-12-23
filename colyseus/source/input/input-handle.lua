-- The input of a room, which the app fills in `handle.data` and sends with `handle:send()` once a step. The handle numbers every input it sends, keeps the inputs that the server has not processed yet for a prediction to replay, and measures the round trip of each input from the acknowledgment of the server, which feeds the clock of the room.
local collections = require('haylen.collections')
local log = require('haylen.log')
local signal = require('haylen.signal')
local Listener = require('colyseus.listener')
local Protocol = require('colyseus.protocol')
local RoomClock = require('colyseus.room-clock')
local InputEncoder = require('colyseus.input.input-encoder')

local InputHandle = {}

InputHandle.kBufferFloor = 64
InputHandle.kBufferRttBudget = 1000
InputHandle.kBufferHeadroom = 1.5
InputHandle.kListenOptions = {owner = true, once = true}

function InputHandle.__index(self, key)
    if key == 'mode' then
        return rawget(self, 'encoder').mode
    elseif key == 'stepSeconds' then
        local tickRate = rawget(self, 'tickRate')
        return tickRate and 1 / tickRate
    elseif key == 'stepMs' then
        local tickRate = rawget(self, 'tickRate')
        return tickRate and 1000 / tickRate
    elseif key == 'subStepSeconds' then
        local tickRate = rawget(self, 'tickRate')
        return tickRate and 1 / tickRate / rawget(self, 'subSteps')
    elseif key == 'subStepMs' then
        local tickRate = rawget(self, 'tickRate')
        return tickRate and 1000 / tickRate / rawget(self, 'subSteps')
    elseif key == 'pendingCount' then
        return rawget(self, 'sentCount') - rawget(self, 'lastProcessed')
    elseif key == 'replayBufferSize' then
        return rawget(self, 'bufferSize')
    end
    return InputHandle[key]
end

-- Makes the handle of the input of `room` with the fields of `schemaType`, the options of the app and the settings that the server announced.
function InputHandle.new(room, schemaType, options, settings)
    local data = {}
    local mode = options.mode or 'reliable'
    local historySize = mode == 'unreliable' and math.max(1, options.historySize or 3) or 1
    local stepMs = settings.tickRate and 1000 / settings.tickRate or 1000 / 60
    local window = InputHandle.kBufferRttBudget + (settings.patchRate or 0)
    local handle = setmetatable({
        data = data,
        room = room,
        schemaType = schemaType,
        encoder = InputEncoder.new(schemaType, data, mode, historySize),
        tickRate = settings.tickRate,
        patchRate = settings.patchRate,
        subSteps = settings.subSteps or 1,
        stampRender = settings.stampRender,
        stampReckon = settings.stampReckon,
        renderDelay = options.renderDelay or 0,
        renderDelayExplicit = options.renderDelay ~= nil,
        renderDelayProvider = nil,
        allowRewind = options.allowRewind,
        bufferSize = math.max(InputHandle.kBufferFloor, math.ceil(window / stepMs * InputHandle.kBufferHeadroom)),
        sentCount = 0,
        lastProcessed = 0,
        epoch = 0,
        inputs = {},
        sendTimes = {},
        reckonTimes = {},
        pendingReckon = 0,
        lastStamp = 0,
        stampRing = {},
        renderDeltaRing = {},
        ringSlots = 0,
        sendSignal = signal.newSignal(),
        writer = collections.newByteWriter(),
        warnedKeys = {},
        warnedOverflow = false,
    }, InputHandle)
    if handle.allowRewind ~= nil and mode == 'unreliable' then
        log.warning('The option "allowRewind" of an unreliable input does nothing, since a packet stamps the times of every input of its ring or of none. Use a reliable input to choose which inputs the server rewinds for.')
    end
    return handle
end

-- Sends the changes of `handle.data` since the last send and returns the number of the input, or 0 when the connection is down and nothing left.
function InputHandle:send()
    local room = self.room
    if not room.connected then
        return 0
    end
    self:warnUnknownFields()
    local ok, bytes = pcall(self.encoder.encode, self.encoder)
    if not ok then
        error(bytes, 2)
    end
    local reliable = self.encoder.mode == 'reliable'
    local stampsEnabled = self.stampReckon or self.stampRender
    local wantStamp = stampsEnabled and reliable and (self.allowRewind == nil or self.allowRewind(self.data))
    local wantRingStamp = stampsEnabled and not reliable
    local both = self.stampReckon and self.stampRender

    local code = reliable and Protocol.kRoomInputReliable or Protocol.kRoomInputUnreliable
    if wantStamp or wantRingStamp then
        code = code | Protocol.kTimed
    end
    local writer = self.writer
    writer:clear()
    writer:writeU8(code)
    if wantRingStamp then
        self:writeRingStamps(writer)
    elseif wantStamp then
        local stamp, renderDelta = self:sampleStamp()
        Protocol.writeNumber(writer, stamp - self.lastStamp)
        self.lastStamp = stamp
        if both then
            writer:writeU16(renderDelta)
        end
    else
        self.pendingReckon = 0
    end
    writer:writeBytes(bytes)
    if reliable then
        room.transport:send(writer:toString())
    else
        room.transport:sendUnreliable(writer:toString())
    end

    local seq
    if reliable then
        self.sentCount = self.sentCount + 1
        seq = self.sentCount
    else
        self.sentCount = self.encoder.seq
        seq = self.sentCount
    end
    self:recordSent(seq)
    return seq
end

-- Writes the times of every input of the ring of an unreliable packet: their count, the time of the newest and the difference of each one to the one before it.
function InputHandle:writeRingStamps(writer)
    local stamp, renderDelta = self:sampleStamp()
    local size = self.encoder.historySize
    local seq = self.encoder.seq
    self.ringSlots = math.min(self.ringSlots + 1, size)
    self.stampRing[seq % size] = stamp
    Protocol.writeNumber(writer, self.ringSlots)
    writer:writeU32(stamp)
    InputHandle.writeSeriesDeltas(writer, self.stampRing, seq, self.ringSlots, size)
    if self.stampReckon and self.stampRender then
        self.renderDeltaRing[seq % size] = renderDelta
        writer:writeU16(renderDelta)
        InputHandle.writeSeriesDeltas(writer, self.renderDeltaRing, seq, self.ringSlots, size)
    end
end

function InputHandle.writeSeriesDeltas(writer, ring, seq, count, size)
    for offset = 1, count - 1 do
        Protocol.writeNumber(writer, ring[(seq - offset + 1) % size] - ring[(seq - offset) % size])
    end
end

-- Returns the time of the server that the input stamps and the delay of what the player saw, both 0 until the clock heard the server.
function InputHandle:sampleStamp()
    local clock = self.room.clock
    local synced = clock:lastServerTime() > 0
    local reckon = 0
    local renderDelta = 0
    if synced then
        reckon = math.floor(math.max(0, clock:serverNow()) + 0.5) & 0xffffffff
        renderDelta = math.floor(math.min(0xffff, math.max(0, self:resolveRenderDelay() + clock:smoothedRtt() / 2)) + 0.5)
    end
    self.pendingReckon = reckon
    if self.stampReckon then
        return reckon, renderDelta
    end
    return reckon > renderDelta and reckon - renderDelta or 0, renderDelta
end

-- Makes the input stamp the delay that `provider()` returns, such as the delay of a prediction, unless the option `renderDelay` gave one, so the delay that the app draws with and the delay that the server rewinds by stay one value.
function InputHandle:bindRenderDelay(provider)
    if type(provider) ~= 'function' then
        error(string.format('The provider of "input:bindRenderDelay" is a function, not a %s.', type(provider)), 2)
    end
    if not self.renderDelayExplicit then
        self.renderDelayProvider = provider
    end
end

function InputHandle:resolveRenderDelay()
    local provider = self.renderDelayProvider
    if provider ~= nil then
        return provider()
    end
    return self.renderDelay
end

function InputHandle:recordSent(seq)
    local slot = seq % self.bufferSize
    self.inputs[slot] = self.encoder:copy()
    self.sendTimes[slot] = RoomClock.now()
    if self.stampReckon then
        self.reckonTimes[slot] = self.pendingReckon
    end
    self.sendSignal:emit(seq)
end

function InputHandle:warnUnknownFields()
    local fields = self.schemaType.fieldsByName
    for key in pairs(self.data) do
        if fields[key] == nil and not self.warnedKeys[key] then
            self.warnedKeys[key] = true
            log.warning(string.format('The input of the Colyseus room "%s" has no field "%s", so its value never reaches the server.', self.room.name, tostring(key)))
        end
    end
end

-- Calls `listener(seq)` after every send and returns its `Listener`.
function InputHandle:onSend(listener, options)
    if type(listener) ~= 'function' then
        error('The listener of "input:onSend" is a function, not a ' .. type(listener) .. '.', 2)
    end
    options = options or {}
    if type(options) ~= 'table' then
        error(string.format('The options of "input:onSend" are a table, not a %s.', type(options)), 2)
    end
    for key in pairs(options) do
        if not InputHandle.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    return Listener.new(self.sendSignal:connect(listener, {owner = options.owner, once = options.once}))
end

-- Returns the values of the input `seq` that the server has not processed yet, or `nil`.
function InputHandle:at(seq)
    if seq <= self.lastProcessed or seq > self.sentCount then
        return nil
    end
    if self.sentCount - seq >= self.bufferSize then
        if not self.warnedOverflow then
            self.warnedOverflow = true
            log.warning(string.format('The inputs of the Colyseus room "%s" outran the %d that it keeps for a replay, since the round trip is too long for the rate of the inputs.', self.room.name, self.bufferSize))
        end
        return nil
    end
    return self.inputs[seq % self.bufferSize]
end

-- Returns the time of the server that the input `seq` stamped, or 0.
function InputHandle:reckonTimeAt(seq)
    if seq <= self.lastProcessed or seq > self.sentCount or self.sentCount - seq >= self.bufferSize then
        return 0
    end
    return self.reckonTimes[seq % self.bufferSize] or 0
end

-- Starts the numbering again from the inputs that were sent, so the next send writes every field, as after a reconnection, and counts the reset in `epoch`.
function InputHandle:reset()
    self.encoder:reset()
    self.sentCount = self.encoder.seq
    self.lastProcessed = self.encoder.seq
    self.lastStamp = 0
    self.ringSlots = 0
    self.sendTimes = {}
    self.epoch = self.epoch + 1
end

-- Takes the acknowledgment of the last input that the server processed and returns its round trip in milliseconds, or -1.
function InputHandle:ackInput(seq)
    if seq <= self.lastProcessed then
        return -1
    end
    local aged = self.sentCount - seq >= self.bufferSize
    self.lastProcessed = seq
    if aged then
        return -1
    end
    local sentAt = self.sendTimes[seq % self.bufferSize]
    if sentAt == nil or sentAt <= 0 then
        return -1
    end
    return RoomClock.now() - sentAt
end

return InputHandle
