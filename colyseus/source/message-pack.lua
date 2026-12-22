-- The MessagePack of the payloads of the messages of a room, through the MessagePack of `haylen.net`. The server writes its payloads with `msgpackr`, which writes an `undefined` of JavaScript as the extension of type 0 and a `Date` as the timestamp of MessagePack, the extension of type -1, so the plugin adds the extensions of both types once: an `undefined` reads as `nil`, a timestamp reads as an instant of the `datetime` module of Varn, as the official SDK reads a `Date`, and an instant that the app sends travels as a timestamp, as the SDK sends a `Date`.
local collections = require('haylen.collections')
local datetime = require('datetime')
local net = require('haylen.net')

local MessagePack = {}

MessagePack.kUndefined = 0
MessagePack.kTimestamp = -1
MessagePack.installed = false

-- Adds the extensions of the types that the server writes, once for the app.
function MessagePack.install()
    if MessagePack.installed then
        return
    end
    MessagePack.installed = true
    net.addMessagePackExtension(MessagePack.kUndefined, {decode = MessagePack.decodeUndefined})
    net.addMessagePackExtension(MessagePack.kTimestamp, {
        decode = MessagePack.decodeTimestamp,
        encode = MessagePack.encodeTimestamp,
        metatable = getmetatable(datetime.fromMillis(0)),
    })
end

function MessagePack.decodeUndefined()
    return nil
end

-- Reads a timestamp of 4, 8 or 12 bytes, big-endian as MessagePack writes it, into an instant with the milliseconds of the timestamp.
function MessagePack.decodeTimestamp(bytes)
    local reader = collections.newByteReader(bytes, {order = 'big'})
    local seconds
    local nanoseconds = 0
    if #bytes == 4 then
        seconds = reader:readU32()
    elseif #bytes == 8 then
        local word = reader:readU64()
        nanoseconds = (word >> 34) & 0x3fffffff
        seconds = word & 0x3ffffffff
    elseif #bytes == 12 then
        nanoseconds = reader:readU32()
        seconds = reader:readI64()
    else
        error(string.format('The bytes hold a timestamp of %d bytes, and a timestamp of MessagePack holds 4, 8 or 12.', #bytes), 0)
    end
    return datetime.fromMillis(seconds * 1000 + nanoseconds // 1000000)
end

-- Writes an instant as the timestamp of 12 bytes, big-endian, with its milliseconds.
function MessagePack.encodeTimestamp(instant)
    local millis = instant:millis()
    local writer = collections.newByteWriter({order = 'big'})
    writer:writeU32((millis % 1000) * 1000000)
    writer:writeI64(millis // 1000)
    return writer:toString()
end

return MessagePack
