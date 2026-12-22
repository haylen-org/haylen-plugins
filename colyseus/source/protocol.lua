-- The codes of the messages between a Colyseus client and its server, and the writers of the values that the head of a message holds: strings and numbers in the compact form of the schemas, little-endian, which the server reads with the decoder of its state, written into a byte writer of `haylen.collections`.
local Protocol = {}

Protocol.kJoinRoom = 10
Protocol.kError = 11
Protocol.kLeaveRoom = 12
Protocol.kRoomData = 13
Protocol.kRoomState = 14
Protocol.kRoomStatePatch = 15
Protocol.kRoomDataBytes = 17
Protocol.kPing = 18
Protocol.kRoomInputReliable = 19
Protocol.kRoomInputUnreliable = 20
Protocol.kRoomRequest = 21
Protocol.kRoomResponse = 22

-- The bits of the first byte of a message that add a prefix to it, and the mask of its code.
Protocol.kTimed = 0x80
Protocol.kUnreliable = 0x40
Protocol.kCodeMask = 0x1f

Protocol.kResponseOk = 0
Protocol.kResponseRejected = 1
Protocol.kResponseError = 2

Protocol.kSectionInputReflection = 1
Protocol.kSectionInputOptions = 2

-- The close codes of the connection of a room.
Protocol.kCloseCodes = {
    normalClosure = 1000,
    goingAway = 1001,
    noStatusReceived = 1005,
    abnormalClosure = 1006,
    consented = 4000,
    serverShutdown = 4001,
    withError = 4002,
    failedToReconnect = 4003,
    mayTryReconnect = 4010,
}

-- The codes of the errors that the server reports, with 4217 also for a message of the server that the client cannot read.
Protocol.kErrorCodes = {
    matchmakeNoHandler = 520,
    matchmakeInvalidCriteria = 521,
    matchmakeInvalidRoomId = 522,
    matchmakeUnhandled = 523,
    matchmakeExpired = 524,
    authFailed = 525,
    applicationError = 526,
    invalidPayload = 4217,
}

-- The close codes after which a room reconnects instead of leaving.
Protocol.kDropCodes = {[1001] = true, [1005] = true, [1006] = true, [4010] = true}

-- Writes a string into the byte writer `writer`, with its length in the compact form of the schemas.
function Protocol.writeString(writer, value)
    local length = #value
    if length < 0x20 then
        writer:writeU8(0xa0 | length)
    elseif length < 0x100 then
        writer:writeU8(0xd9)
        writer:writeU8(length)
    elseif length < 0x10000 then
        writer:writeU8(0xda)
        writer:writeU16(length)
    else
        writer:writeU8(0xdb)
        writer:writeU32(length)
    end
    writer:writeBytes(value)
end

-- Writes a number into the byte writer `writer` in the compact form of the schemas: a small integer in its first byte, an integer of the fewest bytes that hold it, or a 64-bit float.
function Protocol.writeNumber(writer, value)
    if math.type(value) ~= 'integer' then
        writer:writeU8(0xcb)
        writer:writeF64(value)
    elseif value >= 0 then
        if value < 0x80 then
            writer:writeU8(value)
        elseif value < 0x100 then
            writer:writeU8(0xcc)
            writer:writeU8(value)
        elseif value < 0x10000 then
            writer:writeU8(0xcd)
            writer:writeU16(value)
        elseif value < 0x100000000 then
            writer:writeU8(0xce)
            writer:writeU32(value)
        else
            writer:writeU8(0xcf)
            writer:writeU64(value)
        end
    elseif value >= -0x20 then
        writer:writeU8(0xe0 | (value + 0x20))
    elseif value >= -0x80 then
        writer:writeU8(0xd0)
        writer:writeI8(value)
    elseif value >= -0x8000 then
        writer:writeU8(0xd1)
        writer:writeI16(value)
    elseif value >= -0x80000000 then
        writer:writeU8(0xd2)
        writer:writeI32(value)
    else
        writer:writeU8(0xd3)
        writer:writeI64(value)
    end
end

-- Writes the type of a message, a string or an integer, into the byte writer `writer`.
function Protocol.writeType(writer, messageType)
    if type(messageType) == 'string' then
        Protocol.writeString(writer, messageType)
    else
        Protocol.writeNumber(writer, messageType)
    end
end

-- Tells whether the value at the position of a reader is a string, as the type of a message from the server may be a string or a number.
function Protocol.isString(reader)
    local prefix = reader:peek()
    return prefix ~= nil and ((prefix >= 0xa0 and prefix < 0xc0) or prefix == 0xd9 or prefix == 0xda or prefix == 0xdb)
end

-- Checks the type of a message that the app sends, a string or an integer, raising at the caller `level` levels up.
function Protocol.checkType(messageType, name, level)
    if type(messageType) ~= 'string' and math.type(messageType) ~= 'integer' then
        error(string.format('The type of a message of "%s" is a string or an integer, not a %s.', name, type(messageType)), level)
    end
end

return Protocol
