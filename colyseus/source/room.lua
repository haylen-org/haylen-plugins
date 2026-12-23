-- A room of a Colyseus server that the client joined, over a WebSocket or a WebTransport session, with the names and the signatures of the official SDK. It decodes the state that the server keeps in sync, hands the messages of the server to the listeners of each type, answers requests and pings, and reconnects on its own when the connection drops, with the messages that the app sends meanwhile kept until the connection is back. Every time is in milliseconds, as in the SDK.
local async = require('async')
local collections = require('haylen.collections')
local datetime = require('datetime')
local log = require('haylen.log')
local signal = require('haylen.signal')
local timer = require('haylen.timer')
local Call = require('colyseus.call')
local Listener = require('colyseus.listener')
local MessagePack = require('colyseus.message-pack')
local OwnerWatch = require('colyseus.owner-watch')
local Protocol = require('colyseus.protocol')
local RoomClock = require('colyseus.room-clock')
local RoomInput = require('colyseus.input.room-input')
local Reader = require('colyseus.schema.reader')
local Reflection = require('colyseus.schema.reflection')

local Room = {}

-- The milliseconds that a request waits for its answer when its options give no `timeout`, which the app may change, as `Room.defaultRequestTimeout` of the SDK.
Room.defaultRequestTimeout = 10000

Room.kSignals = {'stateChange', 'error', 'leave', 'drop', 'reconnect'}
Room.kListenOptions = {owner = true, once = true}
Room.kRequestOptions = {timeout = true, mode = true, owner = true, cancel = true}
Room.kInputOptions = {mode = true, historySize = true, renderDelay = true, allowRewind = true}
Room.kLeaveTimeout = 10000

function Room.__index(self, key)
    if key == 'state' then
        local decoder = rawget(self, 'decoder')
        return decoder and decoder.state
    elseif key == 'connected' then
        local transport = rawget(self, 'transport')
        return rawget(self, 'joinedAt') ~= nil and transport ~= nil and transport:isOpen()
    end
    return Room[key]
end

-- The settings and the state of the reconnection of a room, as the SDK keeps them on `room.reconnection`, which the app may change before the connection drops.
function Room.newReconnection()
    return {
        enabled = true,
        retryCount = 0,
        maxRetries = 15,
        delay = 100,
        minDelay = 100,
        maxDelay = 5000,
        minUptime = 5000,
        backoff = function(attempt, delay)
            return math.floor(2 ^ attempt * delay)
        end,
        maxEnqueuedMessages = 10,
        enqueuedMessages = {},
        isReconnecting = false,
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
        transport = nil,
        writer = collections.newByteWriter(),
        joinedAt = nil,
        joinCall = nil,
        leaveCode = nil,
        leaving = false,
        retryTimer = nil,
        stateReceived = false,
        lastUnreliableSeq = 0,
        nextRequestId = 0,
        requests = {},
        pings = {},
        signals = {},
        messageSignals = {},
        unheard = {},
    }, Room)
    for _, name in ipairs(Room.kSignals) do
        room.signals[name] = signal.newSignal()
    end
    room.ownerWatch = OwnerWatch.new(owner, function()
        local call = room.joinCall
        if call ~= nil then
            call:stop('cancelled', string.format('The call "%s" was cancelled.', call.name))
        end
        room:leaveWithConsent()
    end)
    return room
end

-- Calls `listener(state)` after every change of the state that the server sends.
function Room:onStateChange(listener, options)
    return self:listen('stateChange', listener, options, 'room:onStateChange')
end

-- Calls `listener(code, message)` for every error of the server or of the connection.
function Room:onError(listener, options)
    return self:listen('error', listener, options, 'room:onError')
end

-- Calls `listener(code, reason)` once the room ends, whichever way it ends.
function Room:onLeave(listener, options)
    return self:listen('leave', listener, options, 'room:onLeave')
end

-- Calls `listener(code, reason)` when the connection drops and the room starts to reconnect.
function Room:onDrop(listener, options)
    return self:listen('drop', listener, options, 'room:onDrop')
end

-- Calls `listener()` once the room reconnected after a drop.
function Room:onReconnect(listener, options)
    return self:listen('reconnect', listener, options, 'room:onReconnect')
end

function Room:listen(event, listener, options, name)
    if type(listener) ~= 'function' then
        error(string.format('The listener of "%s" is a function, not a %s.', name, type(listener)), 3)
    end
    options = Room.checkOptions(options, Room.kListenOptions, name, 4)
    return Listener.new(self.signals[event]:connect(listener, {owner = options.owner, once = options.once}))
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
    return Listener.new(listeners:connect(listener, {owner = options.owner, once = options.once}))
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

-- Sends a message of a type, a string or an integer, with a payload that travels as MessagePack. A message sent while the connection is down waits for it, up to `room.reconnection.maxEnqueuedMessages` messages, and the oldest one leaves first. With `callback`, the message is a request whose answer reaches `callback(response, failure)`, as `room:request` describes.
function Room:send(messageType, payload, callback)
    Protocol.checkType(messageType, 'room:send', 3)
    if callback == nil then
        self:transmit(self:frame(Protocol.kRoomData, messageType, payload), 'enqueue')
        return
    end
    if type(callback) ~= 'function' then
        error('The callback of "room:send" is a function, not a ' .. type(callback) .. '.', 2)
    end
    local promise = self:request(messageType, payload)
    async.spawn(function()
        local outcome = async.allSettled({promise}):await()[1]
        if outcome.ok then
            callback(outcome.value, nil)
        else
            callback(nil, outcome.error)
        end
    end)
end

-- Sends a message that may be lost, which leaves at once when the connection is up and never waits for it.
function Room:sendUnreliable(messageType, payload)
    Protocol.checkType(messageType, 'room:sendUnreliable', 3)
    self:transmit(self:frame(Protocol.kRoomData, messageType, payload), 'unreliable')
end

-- Sends a message of a type whose payload is the string `bytes` as it is.
function Room:sendBytes(messageType, bytes)
    Protocol.checkType(messageType, 'room:sendBytes', 3)
    if type(bytes) ~= 'string' then
        error('The bytes of "room:sendBytes" are a string, not a ' .. type(bytes) .. '.', 2)
    end
    local writer = self.writer
    writer:clear()
    writer:writeU8(Protocol.kRoomDataBytes)
    Protocol.writeType(writer, messageType)
    writer:writeBytes(bytes)
    self:transmit(writer:toString(), 'enqueue')
end

-- Returns the bytes of a message with the code `code`, the type and the payload in MessagePack.
function Room:frame(code, messageType, payload)
    local writer = self.writer
    writer:clear()
    writer:writeU8(code)
    Protocol.writeType(writer, messageType)
    if payload ~= nil then
        writer:writeBytes(MessagePack.codec:encode(payload))
    end
    return writer:toString()
end

-- Sends the bytes of a message. A message that waits for the connection with `delivery` set to `enqueue` waits while it is down, and one that may be lost with `unreliable` leaves on the unreliable channel of the transport.
function Room:transmit(data, delivery)
    if self.leaveCode ~= nil then
        return
    end
    if self.connected then
        if delivery == 'unreliable' then
            self.transport:sendUnreliable(data)
        else
            self.transport:send(data)
        end
        return
    end
    if delivery ~= 'enqueue' then
        return
    end
    local enqueued = self.reconnection.enqueuedMessages
    enqueued[#enqueued + 1] = {data = data}
    while #enqueued > self.reconnection.maxEnqueuedMessages do
        table.remove(enqueued, 1)
    end
end

-- Sends a message and resolves with what the handler of its type on the server returns, or fails with the code `rejected` when the handler rejects it, `server` when it fails, `closed` when the connection is down or ends first and `timeout` after the option `timeout`, `Room.defaultRequestTimeout` milliseconds by default. The option `mode` is `reliable`, the default, or `unreliable`.
function Room:request(messageType, payload, options)
    Protocol.checkType(messageType, 'room:request', 3)
    options = Room.checkOptions(options, Room.kRequestOptions, 'room:request', 3)
    local timeout = Call.timeout(options, Room.defaultRequestTimeout, 'room:request', 3)
    local mode = options.mode or 'reliable'
    if mode ~= 'reliable' and mode ~= 'unreliable' then
        error(string.format('The option "mode" of "room:request" is "reliable" or "unreliable", not "%s".', tostring(mode)), 2)
    end
    local requestId = self.nextRequestId
    self.nextRequestId = (self.nextRequestId + 1) & 0xffffffff
    local call = Call.new('room:request', function()
        self.requests[requestId] = nil
    end)
    call.messageType = messageType
    if not self.connected then
        call:reject('closed', string.format('The request "%s" of the Colyseus room "%s" needs an open connection.', tostring(messageType), self.name))
        return call:start(timeout, options)
    end
    self.requests[requestId] = call
    local writer = self.writer
    writer:clear()
    writer:writeU8(Protocol.kRoomRequest)
    Protocol.writeNumber(writer, requestId)
    Protocol.writeType(writer, messageType)
    if payload ~= nil then
        writer:writeBytes(MessagePack.codec:encode(payload))
    end
    self:transmit(writer:toString(), mode)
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

-- Measures the round trip to the server and calls `callback(milliseconds)` once it answers. A room whose connection is down sends no ping, as in the SDK.
function Room:ping(callback)
    if type(callback) ~= 'function' then
        error('The callback of "room:ping" is a function, not a ' .. type(callback) .. '.', 2)
    end
    if not self.connected then
        return
    end
    self.pings[#self.pings + 1] = {callback = callback, sentAt = datetime.now():millis()}
    self.transport:send(string.char(Protocol.kPing))
end

-- Leaves the room and resolves with the close code. A consented leave, the default, tells the server and ends the reconnection, while `consented` set to `false` closes the connection as a drop, after which the room reconnects as usual. The options take the `owner`, the `cancel` and the `timeout` in milliseconds of the promise.
function Room:leave(consented, options)
    if consented ~= nil and type(consented) ~= 'boolean' then
        error(string.format('The argument "consented" of "room:leave" is a boolean, not a %s.', type(consented)), 2)
    end
    options = Room.checkOptions(options, Call.kOptions, 'room:leave', 3)
    local timeout = Call.timeout(options, Room.kLeaveTimeout, 'room:leave', 3)
    local call = Call.new('room:leave')
    if self.leaveCode ~= nil then
        call:resolve(self.leaveCode)
        return call:start(timeout, options)
    end
    self.signals.leave:connect(function(code)
        call:resolve(code)
    end, {once = true})
    if consented == false then
        if self.transport ~= nil then
            self.transport:close(Protocol.kCloseCodes.mayTryReconnect)
        else
            self:finish(Protocol.kCloseCodes.consented)
        end
    else
        self:leaveWithConsent()
    end
    return call:start(timeout, options)
end

-- Leaves with consent: it tells the server over an open connection, stops a reconnection that runs and ends a room without a connection at once.
function Room:leaveWithConsent()
    if self.leaveCode ~= nil then
        return
    end
    self.leaving = true
    if self.reconnection.isReconnecting or self.transport == nil then
        self:finish(Protocol.kCloseCodes.consented)
    elseif self.connected then
        self.transport:send(string.char(Protocol.kLeaveRoom))
    elseif self.joinedAt ~= nil then
        self:finish(Protocol.kCloseCodes.consented)
    end
end

-- Ends the room once, whichever way it ends, and tells the listeners of `leave`.
function Room:finish(code, reason)
    if self.leaveCode ~= nil then
        return
    end
    self.leaveCode = code
    self.reconnection.isReconnecting = false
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
    if self.transport ~= nil then
        self.transport:close()
    end
    if not ok then
        error(failure, 0)
    end
end

-- Opens the connection of the room, settling `call` once the server welcomes the client. A reconnection gives the `reconnectionToken` of the seat and `skipHandshake`, which asks the server to leave out the description of the state that the room already has.
function Room:connect(reconnection, call)
    self.joinCall = call
    local transport
    local handlers = {
        message = function(data)
            if transport == self.transport and self.leaveCode == nil then
                self:receive(data)
            end
        end,
        failed = function(failure)
            if transport == self.transport then
                self:failConnection(failure)
            end
        end,
        closed = function(code, reason)
            if transport == self.transport then
                self:onClosed(code, reason)
            end
        end,
    }
    local ok, opened = pcall(self.client.openTransport, self.client, self.reservation, reconnection, handlers)
    if not ok then
        self:failConnection(Call.failureOf(opened))
        self:onClosed(Protocol.kCloseCodes.abnormalClosure, 'The connection did not open.')
        return
    end
    transport = opened
    self.transport = opened
end

-- Tells the join and the listeners of `error` that the connection failed with `failure`, the table `{code, message}` of a transport. The join carries its code in the `data` of its own failure, while the listeners hear the close code of the SDK.
function Room:failConnection(failure)
    if self.joinedAt == nil and self.joinCall ~= nil then
        self.joinCall:reject('connection', string.format('The connection to the Colyseus room "%s" failed: %s', self.name, failure.message), {code = failure.code})
    end
    self.signals.error:emit(Protocol.kCloseCodes.abnormalClosure, failure.message)
end

function Room:onClosed(code, reason)
    for requestId, call in pairs(self.requests) do
        self.requests[requestId] = nil
        call:reject('closed', string.format('The connection of the Colyseus room "%s" closed before the server answered the request "%s".', self.name, tostring(call.messageType)))
    end
    self.pings = {}
    if self.leaveCode ~= nil then
        return
    end
    if self.joinedAt == nil and not self.reconnection.isReconnecting then
        if self.joinCall ~= nil then
            self.joinCall:reject('closed', string.format('The Colyseus room "%s" closed with the code %d before it joined. %s', self.name, code, reason))
        end
        self:finish(self.leaving and Protocol.kCloseCodes.consented or code, reason)
        return
    end
    if not Protocol.kDropCodes[code] then
        self:finish(code, reason)
        return
    end
    if self.reconnection.isReconnecting then
        self:retry()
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
    if datetime.now():millis() - self.joinedAt < settings.minUptime then
        self:finish(Protocol.kCloseCodes.abnormalClosure, 'The room was joined too shortly before the connection dropped to reconnect.')
        return
    end
    settings.isReconnecting = true
    settings.retryCount = 0
    if self.inputState ~= nil then
        self.inputState:reset()
    end
    self:retry()
end

function Room:retry()
    local settings = self.reconnection
    if settings.retryCount >= settings.maxRetries then
        self:finish(Protocol.kCloseCodes.failedToReconnect, 'The room reconnected as many times as it may and failed each time.')
        return
    end
    settings.retryCount = settings.retryCount + 1
    local delay = math.min(settings.maxDelay, math.max(settings.minDelay, settings.backoff(settings.retryCount, settings.delay)))
    self.retryTimer = timer.after(delay / 1000, function()
        self.retryTimer = nil
        local token = string.match(self.reconnectionToken, ':(.*)$')
        self:connect({reconnectionToken = token, skipHandshake = true}, nil)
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
        self:leaveWithConsent()
    elseif code == Protocol.kRoomState then
        self:onState(reader, data)
    elseif code == Protocol.kRoomStatePatch then
        self:onPatch(reader, data, first)
    elseif code == Protocol.kRoomData then
        local messageType = Room.readType(reader)
        local payload = nil
        if reader:hasMore() then
            payload = Room.decodePayload(reader:readRest())
        end
        self:deliver(messageType, payload)
    elseif code == Protocol.kRoomDataBytes then
        local messageType = Room.readType(reader)
        self:deliver(messageType, reader:readRest())
    elseif code == Protocol.kRoomResponse then
        self:onResponse(reader, data)
    elseif code == Protocol.kPing then
        local ping = table.remove(self.pings, 1)
        if ping ~= nil then
            ping.callback(datetime.now():millis() - ping.sentAt)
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
    local ok, payload = pcall(MessagePack.codec.decode, MessagePack.codec, bytes)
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
        local first = reader.position
        reader:skip(length)
        local decoder, problem = Reflection.decode(data, first, first + length - 1)
        if decoder == nil then
            Reader.fail(problem)
        end
        if self.decoder == nil then
            self.decoder = decoder
        end
    end
    while reader:hasMore() do
        local tag = reader:readUint8()
        local size = reader:readNumber()
        if math.type(size) ~= 'integer' or size < 0 or size > reader:remaining() then
            Reader.fail('A section of the welcome of the server is longer than its message.')
        end
        local first = reader.position
        local last = first + size - 1
        reader:skip(size)
        if tag == Protocol.kSectionInputReflection then
            self.inputState = self.inputState or RoomInput.new(self)
            self.inputState:applyReflection(data, first, last)
        elseif tag == Protocol.kSectionInputOptions then
            self.inputState = self.inputState or RoomInput.new(self)
            self.inputState:applyOptions(Reader.new(data, first, last))
        end
    end
    if self.inputState ~= nil and self.inputState.patchRate ~= nil and self.clock.setPatchInterval ~= nil then
        self.clock:setPatchInterval(self.inputState.patchRate)
    end
    self:welcome(token)
end

-- Reads a string of the welcome, a length of one byte and its bytes.
function Room.readShortString(reader)
    return reader:readBytes(reader:readUint8())
end

function Room:welcome(token)
    self.reconnectionToken = self.roomId .. ':' .. token
    local reconnected = self.joinedAt ~= nil
    if not reconnected then
        self.joinedAt = datetime.now():millis()
    end
    self.reconnection.isReconnecting = false
    self.transport:send(string.char(Protocol.kJoinRoom))
    local enqueued = self.reconnection.enqueuedMessages
    self.reconnection.enqueuedMessages = {}
    for _, message in ipairs(enqueued) do
        self.transport:send(message.data)
    end
    if self.leaving then
        self:leaveWithConsent()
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
        payload = Room.decodePayload(reader:readRest())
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
