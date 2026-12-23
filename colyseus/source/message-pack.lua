-- The MessagePack of the payloads of the messages of a room, a codec of `haylen.net` that belongs to the plugin alone. The server writes its payloads with `msgpackr`, which writes an `undefined` of JavaScript as the extension of type 0, which the codec reads as `nil`, and a `Date` as the timestamp of MessagePack, which the engine reads and writes as a `haylen.MessagePackTimestamp`.
local net = require('haylen.net')

local MessagePack = {}

MessagePack.kUndefined = 0

function MessagePack.decodeUndefined()
    return nil
end

MessagePack.codec = net.newMessagePack({extensions = {{type = MessagePack.kUndefined, decode = MessagePack.decodeUndefined}}})

return MessagePack
