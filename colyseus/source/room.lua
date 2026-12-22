-- A room of a Colyseus server that the client joined, over a WebSocket. It decodes the state that the server keeps in sync, hands the messages of the server to the listeners of each type, answers requests and pings, and reconnects on its own when the connection drops, with the messages that the app sends meanwhile kept until the connection is back.
local async = require('async')
local datetime = require('datetime')
local log = require('haylen.log')
local net = require('haylen.net')
local signal = require('haylen.signal')
local timer = require('haylen.timer')
local Call = require('colyseus.call')
local OwnerWatch = require('colyseus.owner-watch')
local Protocol = require('colyseus.protocol')
local RoomClock = require('colyseus.room-clock')
local RoomInput = require('colyseus.input.room-input')
local Reader = require('colyseus.schema.reader')
local Reflection = require('colyseus.schema.reflection')

local Room = {}

Room.kEvents = {stateChange = true, error = true, leave = true, drop = true, reconnect = true}
Room.kListenOptions = {owner = true}
Room.kLeaveOptions = {consented = true, owner = true, cancel = true, timeout = true}
Room.kInputOptions = {mode = true, historySize = true, renderDelay = true, allowRewind = true}
Room.kRequestTimeout = 10
Room.kLeaveTimeout = 10
Room.kPingTimeout = 10

function Room.__index(self, key)
    if key == 'state' then
        local decoder = rawget(self, 'decoder')
        return decoder and decoder.state
    elseif key == 'connected' then
        local socket = rawget(self, 'socket')
        return rawget(self, 'joinedAt') ~= nil and socket ~= nil and socket.state == 'open'
    end
    return Room[key]
end

-- The settings of the reconnection of a room, which the app may change on `room.reconnection` before the connection drops. Every time is in seconds.
function Room.newReconnection()
    return {
        enabled = true,
        maxRetries = 15,
        delay = 0.1,
        minDelay = 0.1,
        maxDelay = 5,
        minUptime = 5,
        maxEnqueuedMessages = 10,
        backoff = function(attempt, delay)
            return 2 ^ attempt * delay
        end,
    }
end

-- Makes the room of a seat reservation, which leaves with consent once `owner`, or the default owner of Haylen when it is nil, ends.
function Room.new(client, reservation, owner)
    local room = setmetatable({
        client = client,
        name = reservation.name,
        roomId = reservation.roomId,
        reservation = reservation,
        sessionId = reservation.sessionId,
        reconnectionToken = nil,
        reconnection = Room.newReconnection(),
        decoder = nil,
        clock = RoomClock.new(),
        inputState = nil,
        socket = nil,
        joinedAt = nil,
        joinCall = nil,
        leaveCode = nil,
        leaving = false,
        reconnecting = false,
        retryCount = 0,
        retryTimer = nil,
        stateReceived = false,
        lastUnreliableSeq = 0,
        enqueued = {},
        nextRequestId = 0,
        requests = {},
        pings = {},
        signals = {},
        messageSignals = {},
        unheard = {},
    }, Room)
    for event in pairs(Room.kEvents) do
        room.signals[event] = signal.newSignal()
    end
    room.ownerWatch = OwnerWatch.new(owner, function()
        local call = room.joinCall
        if call ~= nil then
            call:stop('cancelled', string.format('The call "%s" was cancelled.', call.name))
        end
        room:leave()
    end)
    return room
end

-- Listens to an event of the room and returns its `Connection`: `stateChange` with the state, `error` with the code and the message, `leave` and `drop` with the code and the reason, and `reconnect`.
function Room:on(event, listener, options)
    local listeners = self.signals[event]
    if listeners == nil then
        error('The Colyseus room has no event "' .. tostring(event) .. '". Its events are "stateChange", "error", "leave", "drop" and "reconnect".', 2)
    end
    if type(listener) ~= 'function' then
        error('The listener of "room:on" is a function, not a ' .. type(listener) .. '.', 2)
    end
    options = Room.checkOptions(options, Room.kListenOptions, 'room:on', 3)
    return listeners:connect(listener, {owner = options.owner})
end

-- Calls `listener(payload)` for every message of the type `messageType` that the server sends, or `listener(type, payload)` for every message that no listener of its type hears with the type `'*'`.
function Room:onMessage(messageType, listener, options)
    Protocol.checkType(messageType, 'room:onMessage', 3)
    if type(listener) ~= 'function' then
        error('The listener of "room:onMessage" is a function, not a ' .. type(listener) .. '.', 2)
    end
    options = Room.checkOptions(options, Room.kListenOptions, 'room:onMessage', 3)
    local listeners = self.messageSignals[messageType]
    if listeners == nil then
        listeners = signal.newSignal()
        self.messageSignals[messageType] = listeners
    end
    return listeners:connect(listener, {owner = options.owner})
end

-- Disconnects every listener of the room, of its messages and of its state.
function Room:removeAllListeners()
    for _, listeners in pairs(self.signals) do
        listeners:clear()
    end
    for _, listeners in pairs(self.messageSignals) do
        listeners:clear()
    end
    if self.decoder ~= nil then
        self.decoder.tracker:clear()
    end
end

-- Checks a table of options against the keys it may hold, raising at the caller `level` levels up.
function Room.checkOptions(options, known, name, level)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), level)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', level)
        end
    end
    return options
end

-- Sends a message of a type, a string or an integer, with a payload that travels as MessagePack. A message sent while the connection is down waits for it, up to `room.reconnection.maxEnqueuedMessages` messages, and the oldest one leaves first.
function Room:send(messageType, payload)
    Protocol.checkType(messageType, 'room:send', 3)
    self:transmit(Room.frame(Protocol.kRoomData, messageType, payload), true)
end

-- Sends a message that may be lost, which leaves at once when the connection is up and never waits for it. A WebSocket carries it on its one reliable channel.
function Room:sendUnreliable(messageType, payload)
    Protocol.checkType(messageType, 'room:sendUnreliable', 3)
    self:transmit(Room.frame(Protocol.kRoomData, messageType, payload), false)
end

-- Sends a message of a type whose payload is the string `bytes` as it is.
function Room:sendBytes(messageType, bytes)
    Protocol.checkType(messageType, 'room:sendBytes', 3)
    if type(bytes) ~= 'string' then
        error('The bytes of "room:sendBytes" are a string, not a ' .. type(bytes) .. '.', 2)
    end
    self:transmit(string.char(Protocol.kRoomDataBytes) .. Protocol.encodeType(messageType) .. bytes, true)
end

function Room.frame(code, messageType, payload)
    local head = string.char(code) .. Protocol.encodeType(messageType)
    if payload == nil then
        return head
    end
    return head .. net.encodeMessagePack(payload)
end

function Room:transmit(data, keep)
    if self.leaveCode ~= nil then
        return
    end
    if self.connected then
        self.socket:sendBinary(data)
        return
    end
    if not keep then
        return
    end
    self.enqueued[#self.enqueued + 1] = data
    while #self.enqueued > self.reconnection.maxEnqueuedMessages do
        table.remove(self.enqueued, 1)
    end
end

-- Sends a message and resolves with what the handler of its type on the server returns, or fails with the code `rejected` when the handler rejects it, `server` when it fails, `closed` when the connection ends first and `timeout` after the option `timeout`, 10 seconds by default.
function Room:requestAsync(messageType, payload, options)
    Protocol.checkType(messageType, 'room:requestAsync', 3)
    options = Room.checkOptions(options, Call.kOptions, 'room:requestAsync', 3)
    local timeout = Call.timeout(options, Room.kRequestTimeout, 'room:requestAsync', 3)
    local requestId = self.nextRequestId
    self.nextRequestId = (self.nextRequestId + 1) & 0xffffffff
    local call = Call.new('room:requestAsync', function()
        self.requests[requestId] = nil
    end)
    call.messageType = messageType
    if not self.connected then
        call:reject('closed', string.format('The request "%s" of the Colyseus room "%s" needs an open connection.', tostring(messageType), self.name))
        return call:start(timeout, options)
    end
    self.requests[requestId] = call
    local head = string.char(Protocol.kRoomRequest) .. Protocol.encodeNumber(requestId) .. Protocol.encodeType(messageType)
    self.socket:sendBinary(payload == nil and head or head .. net.encodeMessagePack(payload))
    return call:start(timeout, options)
end

-- Returns the input of the room, which the first call makes with its options, as the README describes.
function Room:input(options)
    options = Room.checkOptions(options, Room.kInputOptions, 'room:input', 3)
    if self.inputState == nil then
        error(string.format('The Colyseus room "%s" declares no input. Its room on the server declares one with "defineInput".', self.name), 2)
    end
    return self.inputState:getHandle(options)
end

-- Measures the round trip to the server and resolves with it in milliseconds.
function Room:pingAsync(options)
    options = Room.checkOptions(options, Call.kOptions, 'room:pingAsync', 3)
    local timeout = Call.timeout(options, Room.kPingTimeout, 'room:pingAsync', 3)
    local call = Call.new('room:pingAsync')
    if not self.connected then
        call:reject('closed', string.format('The Colyseus room "%s" pings only over an open connection.', self.name))
        return call:start(timeout, options)
    end
    call.sentAt = datetime.now():millis()
    self.pings[#self.pings + 1] = call
    self.socket:sendBinary(string.char(Protocol.kPing))
    return call:start(timeout, options)
end

-- Leaves the room and resolves with the close code. A consented leave, the default, tells the server and ends the reconnection, while the option `consented` set to `false` closes the connection as a drop, after which the room reconnects as usual.
function Room:leaveAsync(options)
    options = Room.checkOptions(options, Room.kLeaveOptions, 'room:leaveAsync', 3)
    local timeout = Call.timeout(options, Room.kLeaveTimeout, 'room:leaveAsync', 3)
    local call = Call.new('room:leaveAsync')
    if self.leaveCode ~= nil then
        call:resolve(self.leaveCode)
        return call:start(timeout, options)
    end
    self.signals.leave:connect(function(code)
        call:resolve(code)
    end, {once = true})
    if options.consented == false then
        if self.socket ~= nil then
            self.socket:close(Protocol.kCloseCodes.mayTryReconnect)
        end
    else
        self:leave()
    end
    return call:start(timeout, options)
end

function Room:leave()
    if self.leaveCode ~= nil then
        return
    end
    self.leaving = true
    if self.socket == nil then
        self:finish(Protocol.kCloseCodes.consented)
    elseif self.connected then
        self.socket:sendBinary(string.char(Protocol.kLeaveRoom))
    else
        self:finish(Protocol.kCloseCodes.consented)
    end
end

-- Ends the room once, whichever way it ends, and tells the listeners of `leave`.
function Room:finish(code, reason)
    if self.leaveCode ~= nil then
        return
    end
    self.leaveCode = code
    self.reconnecting = false
    self.ownerWatch:release()
    self.client.rooms[self] = nil
    if self.retryTimer ~= nil then
        self.retryTimer:cancel()
        self.retryTimer = nil
    end
    if self.joinCall ~= nil then
        self.joinCall:reject('closed', string.format('The Colyseus room "%s" closed with the code %d before it joined.', self.name, code))
    end
    local ok, failure = pcall(self.signals.leave.emit, self.signals.leave, code, reason or '')
    self:removeAllListeners()
    if self.socket ~= nil and self.socket.state ~= 'closed' then
        self.socket:close()
    end
    if not ok then
        error(failure, 0)
    end
end

-- Opens the connection to the address of the room for a join or a reconnection, settling `call` once the server welcomes the client.
function Room:connect(url, call)
    self.joinCall = call
    self.url = url
    local socket = net.connectWebSocket(url)
    self.socket = socket
    socket:on('message', function(data, binary)
        if socket == self.socket and binary and self.leaveCode == nil then
            self:receive(data)
        end
    end)
    socket:on('error', function(message)
        if socket == self.socket then
            self:failConnection(message)
        end
    end)
    socket:on('closed', function(code, reason)
        if socket == self.socket then
            self:onClosed(code, reason)
        end
    end)
end

function Room:failConnection(message)
    if self.joinedAt == nil and self.joinCall ~= nil then
        self.joinCall:reject('connection', string.format('The connection to the Colyseus room "%s" failed: %s', self.name, message))
    end
    self.signals.error:emit(Protocol.kCloseCodes.abnormalClosure, message)
end

function Room:onClosed(code, reason)
    for requestId, call in pairs(self.requests) do
        self.requests[requestId] = nil
        call:reject('closed', string.format('The connection of the Colyseus room "%s" closed before the server answered the request "%s".', self.name, tostring(call.messageType)))
    end
    for index, call in ipairs(self.pings) do
        self.pings[index] = nil
        call:reject('closed', string.format('The connection of the Colyseus room "%s" closed before the server answered the ping.', self.name))
    end
    if self.leaveCode ~= nil then
        return
    end
    if self.joinedAt == nil and not self.reconnecting then
        if self.joinCall ~= nil then
            self.joinCall:reject('closed', string.format('The Colyseus room "%s" closed with the code %d before it joined. %s', self.name, code, reason))
        end
        self:finish(self.leaving and Protocol.kCloseCodes.consented or code, reason)
        return
    end
    if self.reconnecting then
        self:retry()
        return
    end
    if not Protocol.kDropCodes[code] then
        self:finish(code, reason)
        return
    end
    if self.leaving then
        self:finish(Protocol.kCloseCodes.consented)
        return
    end
    local ok, failure = pcall(self.signals.drop.emit, self.signals.drop, code, reason)
    self:startReconnection(code, reason)
    if not ok then
        error(failure, 0)
    end
end

function Room:startReconnection(code, reason)
    local settings = self.reconnection
    if not settings.enabled then
        self:finish(code, reason)
        return
    end
    if (datetime.now():millis() - self.joinedAt) / 1000 < settings.minUptime then
        self:finish(Protocol.kCloseCodes.abnormalClosure, 'The room was joined too shortly before the connection dropped to reconnect.')
        return
    end
    self.reconnecting = true
    self.retryCount = 0
    if self.inputState ~= nil then
        self.inputState:reset()
    end
    self:retry()
end

function Room:retry()
    local settings = self.reconnection
    if self.retryCount >= settings.maxRetries then
        self:finish(Protocol.kCloseCodes.failedToReconnect, 'The room reconnected as many times as it may and failed each time.')
        return
    end
    self.retryCount = self.retryCount + 1
    local delay = math.min(settings.maxDelay, math.max(settings.minDelay, settings.backoff(self.retryCount, settings.delay)))
    self.retryTimer = timer.after(delay, function()
        self.retryTimer = nil
        local token = string.match(self.reconnectionToken, ':(.*)$')
        self:connect(self.client:roomEndpoint(self.reservation, {reconnectionToken = token, skipHandshake = '1'}), nil)
    end, {processMode = 'always', unscaled = true})
end

-- Reads one message of the server.
function Room:receive(data)
    local reader = Reader.new(data, 2)
    local first = string.byte(data, 1)
    if first == nil then
        return
    end
    local ok, failure = pcall(self.dispatch, self, first, reader, data)
    if ok then
        return
    end
    if not Reader.isDamaged(failure) then
        error(failure, 0)
    end
    self.signals.error:emit(Protocol.kErrorCodes.invalidPayload, 'A message of the Colyseus room "' .. self.name .. '" is damaged. ' .. failure.message)
end

function Room:dispatch(first, reader, data)
    local code = first & Protocol.kCodeMask
    if first & Protocol.kTimed ~= 0 then
        self:readTimePrefix(reader)
    end
    if code == Protocol.kJoinRoom then
        self:onJoin(reader, data)
    elseif code == Protocol.kError then
        local errorCode = reader:readNumber()
        local message = reader:readString()
        if self.joinedAt == nil and self.joinCall ~= nil then
            self.joinCall:reject('server', string.format('The Colyseus server refused to join the room "%s" with the error %s. %s', self.name, tostring(errorCode), message), {code = errorCode})
        end
        self.signals.error:emit(errorCode, message)
    elseif code == Protocol.kLeaveRoom then
        self:leave()
    elseif code == Protocol.kRoomState then
        self:onState(reader, data)
    elseif code == Protocol.kRoomStatePatch then
        self:onPatch(reader, data, first)
    elseif code == Protocol.kRoomData then
        local messageType = Room.readType(reader)
        local payload = nil
        if reader:hasMore() then
            payload = Room.decodePayload(string.sub(data, reader.position))
        end
        self:deliver(messageType, payload)
    elseif code == Protocol.kRoomDataBytes then
        local messageType = Room.readType(reader)
        self:deliver(messageType, string.sub(data, reader.position))
    elseif code == Protocol.kRoomResponse then
        self:onResponse(reader, data)
    elseif code == Protocol.kPing then
        local call = table.remove(self.pings, 1)
        if call ~= nil then
            call:resolve(datetime.now():millis() - call.sentAt)
        end
    end
end

-- Reads the time of the server and the last input that it processed, which a timed message carries in front of its body, and hands them to the clock with the round trip of that input.
function Room:readTimePrefix(reader)
    local serverNow = reader:readUint32()
    local inputSeq = reader:readUint32()
    local rttSample = -1
    if self.inputState ~= nil then
        rttSample = self.inputState:ackInput(inputSeq)
    end
    self.clock:sample(serverNow, rttSample)
end

function Room.readType(reader)
    if Protocol.isString(reader) then
        return reader:readString()
    end
    return reader:readNumber()
end

function Room.decodePayload(bytes)
    local ok, payload = pcall(net.decodeMessagePack, bytes)
    if not ok then
        Reader.fail(tostring(payload))
    end
    return payload
end

function Room:deliver(messageType, payload)
    local listeners = self.messageSignals[messageType]
    if listeners ~= nil and listeners.size > 0 then
        listeners:emit(payload)
        return
    end
    local any = self.messageSignals['*']
    if any ~= nil and any.size > 0 then
        any:emit(messageType, payload)
        return
    end
    if type(messageType) == 'string' and string.sub(messageType, 1, 2) == '__' then
        return
    end
    if not self.unheard[messageType] then
        self.unheard[messageType] = true
        log.warning(string.format('The Colyseus room "%s" received the message "%s", which no listener of "room:onMessage" hears.', self.name, tostring(messageType)))
    end
end

-- Reads the welcome of the server: the reconnection token, the serializer, the description of the state and the sections that follow, of which the plugin reads the input of the room and skips the others by their length, and acknowledges it.
function Room:onJoin(reader, data)
    local token = Room.readShortString(reader)
    local serializer = Room.readShortString(reader)
    if serializer ~= 'schema' and serializer ~= 'none' then
        Reader.fail(string.format('The server encodes the state with the serializer "%s", which this version of the plugin does not read.', serializer))
    end
    local length = reader:readNumber()
    if math.type(length) ~= 'integer' or length < 0 or length > reader:remaining() then
        Reader.fail('The description of the state is longer than its message.')
    end
    if length > 0 then
        local decoder, problem = Reflection.decode(data, reader.position, reader.position + length - 1)
        if decoder == nil then
            Reader.fail(problem)
        end
        if self.decoder == nil then
            self.decoder = decoder
        end
        reader.position = reader.position + length
    end
    while reader:hasMore() do
        local tag = reader:readUint8()
        local size = reader:readNumber()
        if math.type(size) ~= 'integer' or size < 0 or size > reader:remaining() then
            Reader.fail('A section of the welcome of the server is longer than its message.')
        end
        local last = reader.position + size - 1
        if tag == Protocol.kSectionInputReflection then
            self.inputState = self.inputState or RoomInput.new(self)
            self.inputState:applyReflection(data, reader.position, last)
        elseif tag == Protocol.kSectionInputOptions then
            self.inputState = self.inputState or RoomInput.new(self)
            self.inputState:applyOptions(Reader.new(data, reader.position, last))
        end
        reader.position = last + 1
    end
    if self.inputState ~= nil and self.inputState.patchRate ~= nil and self.clock.setPatchInterval ~= nil then
        self.clock:setPatchInterval(self.inputState.patchRate)
    end
    self:welcome(token)
end

-- Reads a string of the welcome, a length of one byte and its bytes.
function Room.readShortString(reader)
    local length = reader:readUint8()
    reader:need(length)
    local text = string.sub(reader.bytes, reader.position, reader.position + length - 1)
    reader.position = reader.position + length
    return text
end

function Room:welcome(token)
    self.reconnectionToken = self.roomId .. ':' .. token
    local reconnected = self.joinedAt ~= nil
    if not reconnected then
        self.joinedAt = datetime.now():millis()
    end
    self.reconnecting = false
    self.socket:sendBinary(string.char(Protocol.kJoinRoom))
    local enqueued = self.enqueued
    self.enqueued = {}
    for _, message in ipairs(enqueued) do
        self.socket:sendBinary(message)
    end
    if self.leaving then
        self:leave()
    end
    if reconnected then
        self.signals.reconnect:emit()
    elseif self.joinCall ~= nil then
        self.joinCall:resolve(self)
        self.joinCall = nil
    end
end

function Room:onState(reader, data)
    if self.decoder == nil then
        return
    end
    self.lastUnreliableSeq = 0
    local decoded, problem
    if self.stateReceived then
        decoded, problem = self.decoder:decodeResync(data, reader.position)
    else
        decoded, problem = self.decoder:decode(data, reader.position)
    end
    self.stateReceived = true
    self:afterState(decoded, problem)
end

function Room:onPatch(reader, data, first)
    if self.decoder == nil then
        return
    end
    -- A patch that may arrive out of order carries a sequence of 16 bits, and one that is not newer than the last one would write older values, so it is dropped.
    if first & Protocol.kUnreliable ~= 0 then
        local seq = reader:readUint16()
        local delta = (seq - self.lastUnreliableSeq) & 0xffff
        if delta == 0 or delta >= 0x8000 then
            return
        end
        self.lastUnreliableSeq = seq
    end
    self:afterState(self.decoder:decode(data, reader.position))
end

function Room:afterState(decoded, problem)
    if not decoded then
        self.signals.error:emit(Protocol.kErrorCodes.invalidPayload, 'The state of the Colyseus room "' .. self.name .. '" is damaged. ' .. problem)
    end
    self.signals.stateChange:emit(self.decoder.state)
end

function Room:onResponse(reader, data)
    local requestId = reader:readNumber()
    local status = reader:readUint8()
    local payload = nil
    if reader:hasMore() then
        payload = Room.decodePayload(string.sub(data, reader.position))
    end
    local call = self.requests[requestId]
    if call == nil then
        return
    end
    self.requests[requestId] = nil
    if status == Protocol.kResponseOk then
        call:resolve(payload)
    elseif status == Protocol.kResponseRejected then
        call:reject('rejected', string.format('The Colyseus server rejected the request "%s".', tostring(call.messageType)), payload)
    else
        local reason = type(payload) == 'table' and payload.message or nil
        local message = string.format('The handler of the request "%s" failed on the Colyseus server.', tostring(call.messageType))
        if type(reason) == 'string' then
            message = message .. ' ' .. reason
        end
        call:reject('server', message, payload)
    end
end

return Room
