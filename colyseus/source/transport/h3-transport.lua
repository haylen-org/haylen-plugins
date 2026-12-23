-- The transport `h3` of a room, a WebTransport session, as the `H3Transport` of the SDK. The server opens one stream, on which the client asks for its seat and both sides then send the reliable messages in order, while the messages that may be lost travel in datagrams, so a lost one never holds back the others.
local collections = require('haylen.collections')
local log = require('haylen.log')
local net = require('haylen.net')
local timer = require('haylen.timer')
local FrameReader = require('colyseus.transport.frame-reader')
local Protocol = require('colyseus.protocol')

local H3Transport = {}
H3Transport.__index = H3Transport

H3Transport.warnedSize = false

-- Opens the session at the server of the address of a room for `seat`, with its `roomId` and `sessionId`, and on a reconnection its `reconnectionToken` and `skipHandshake`. The `fingerprint` of a seat reservation is the certificate that a server for development signed itself, which the session then trusts. The `handlers` are those of the transport `ws`.
function H3Transport.new(url, seat, fingerprint, handlers)
    local options = nil
    if fingerprint ~= nil then
        options = {serverCertificateHashes = {H3Transport.hashOf(fingerprint)}}
    end
    local session = net.connectWebTransport(H3Transport.originOf(url), options)
    local transport = setmetatable({
        session = session,
        seat = seat,
        handlers = handlers,
        stream = nil,
        reader = FrameReader.new(),
        writer = collections.newByteWriter(),
        answered = false,
        failed = false,
        closing = false,
        closingCode = nil,
    }, H3Transport)
    session:on('stream', function(stream)
        transport:adopt(stream)
    end)
    session:on('datagram', function(bytes)
        if transport.answered then
            transport:receive(false, FrameReader.split(bytes))
        end
    end)
    session:on('error', function(failure)
        transport.failed = true
        handlers.failed(failure)
    end)
    session:on('closed', function(code, reason)
        handlers.closed(transport:closeCode(code), reason)
    end)
    return transport
end

-- Returns the address of the server of `url`, since a session of Colyseus opens at the server and names its room on the stream.
function H3Transport.originOf(url)
    local origin = string.match(url, '^(https://[^/?#]+)')
    if origin == nil then
        error({code = 'invalid', message = string.format('The transport "h3" of a Colyseus client opens addresses that start with "https://", not "%s".', url)}, 0)
    end
    return origin .. '/'
end

-- Returns the hash of a certificate in hexadecimal from the list of its 32 bytes that a seat reservation holds.
function H3Transport.hashOf(fingerprint)
    local digits = {}
    for index, byte in ipairs(type(fingerprint) == 'table' and fingerprint or {}) do
        local whole = math.tointeger(byte)
        if whole == nil or whole < 0 or whole > 255 then
            digits = {}
            break
        end
        digits[index] = string.format('%02x', whole)
    end
    if #digits ~= 32 then
        error({code = 'badData', message = 'The fingerprint of the certificate in the seat reservation of the Colyseus server is no list of 32 bytes.'}, 0)
    end
    return table.concat(digits)
end

-- Tells whether a message leaves at once. The server reads the seat as the first bytes of the stream, whatever follows them, so nothing else leaves before its first message shows that it read them.
function H3Transport:isOpen()
    return self.answered and not self.closing and self.session.state == 'open'
end

-- Takes the first stream that the server opens and asks for the seat on it. The server uses no other stream.
function H3Transport:adopt(stream)
    if self.stream ~= nil then
        return
    end
    self.stream = stream
    stream:on('data', function(bytes)
        self:receive(true, self.reader:push(bytes))
    end)
    stream:on('reset', function()
        self:abandon()
    end)
    stream:on('stopped', function()
        self:abandon()
    end)

    local seat = self.seat
    local writer = self.writer
    writer:clear()
    Protocol.writeString(writer, seat.roomId)
    Protocol.writeString(writer, seat.sessionId)
    if seat.reconnectionToken ~= nil then
        Protocol.writeString(writer, seat.reconnectionToken)
        if seat.skipHandshake then
            writer:writeU8(1)
        end
    end
    stream:write(writer:toString())
end

-- Ends a connection whose stream the server gave up as a drop, so the room reconnects. A session that ends gives up its streams first and tells its close code after them, so the next frame decides, as the SDK decides on its next turn.
function H3Transport:abandon()
    timer.after(0, function()
        if self.session.state == 'open' then
            self:close(Protocol.kCloseCodes.abnormalClosure, 'The stream of the room ended while its session was open.')
        end
    end, {processMode = 'always', unscaled = true})
end

-- Hands over the messages that arrived together, each one even when a listener of another raises an error, and ends the connection when a sentence says that the bytes after them are damaged.
function H3Transport:receive(reliable, frames, problem)
    local failures = {}
    for _, frame in ipairs(frames) do
        if self.closing then
            break
        end
        local refused = false
        if reliable and not self.answered then
            self.answered = true
            refused = (string.byte(frame, 1) or 0) & Protocol.kCodeMask == Protocol.kError
        end
        local ok, failure = pcall(self.handlers.message, frame)
        if not ok then
            failures[#failures + 1] = failure
        end
        if refused then
            self:close(self:refusalCode())
        end
    end

    if problem ~= nil and not self.closing then
        self:close(Protocol.kCloseCodes.withError, problem)
        self.handlers.failed({code = 'badData', message = problem})
    end
    for index = 2, #failures do
        log.error(tostring(failures[index]))
    end
    if #failures > 0 then
        error(failures[1], 0)
    end
end

-- Returns the code with which a server of the transport `ws` closes a seat that it refuses, since a server of the transport `h3` reports the error and leaves the session open.
function H3Transport:refusalCode()
    if self.seat.reconnectionToken ~= nil then
        return Protocol.kCloseCodes.failedToReconnect
    end
    return Protocol.kCloseCodes.withError
end

-- Returns the close code of a room for the code of a session. A session that this side closed ends with its own code, one that failed is a connection that broke, and the code 0 says that the other side gave none.
function H3Transport:closeCode(code)
    if self.closingCode ~= nil then
        return self.closingCode
    end
    if self.failed then
        return Protocol.kCloseCodes.abnormalClosure
    end
    if code == 0 then
        return Protocol.kCloseCodes.noStatusReceived
    end
    return code
end

-- Returns a message with its length in front of it.
function H3Transport:frame(data)
    local writer = self.writer
    writer:clear()
    Protocol.writeNumber(writer, #data)
    writer:writeBytes(data)
    return writer:toString()
end

function H3Transport:send(data)
    self.stream:write(self:frame(data))
end

-- Sends a message that may be lost as a datagram, or on the stream when it is larger than a datagram.
function H3Transport:sendUnreliable(data)
    local frame = self:frame(data)
    local largest = self.session.maxDatagramSize
    if #frame <= largest then
        self.session:sendDatagram(frame)
        return
    end
    if not H3Transport.warnedSize then
        H3Transport.warnedSize = true
        log.warning(string.format('A message of a Colyseus room that may be lost takes %d bytes, more than the %d bytes of a datagram of its connection, so it travels on the reliable stream. Send smaller messages to keep them unreliable.', #frame, largest))
    end
    self.stream:write(frame)
end

function H3Transport:close(code, reason)
    if self.closing then
        return
    end
    self.closing = true
    self.closingCode = code
    self.session:close(code or 0, reason or '')
end

return H3Transport
