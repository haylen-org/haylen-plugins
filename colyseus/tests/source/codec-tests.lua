-- The tests of the codec of the messages, which need no server: the bytes that the MessagePack of a Colyseus server writes for each kind of value, read by the plugin, and the values of the plugin, written and read again.
local net = require('haylen.net')
local Check = require('check')
local MessagePack = require('colyseus.message-pack')

local CodecTests = {}

CodecTests.cases = {}

function CodecTests.add(name, run)
    CodecTests.cases[#CodecTests.cases + 1] = {name = name, run = run}
end

-- Returns the bytes of a text in hexadecimal.
function CodecTests.bytes(text)
    return (string.gsub(text, '%x%x', function(digits)
        return string.char(tonumber(digits, 16))
    end))
end

function CodecTests.decode(text)
    return MessagePack.codec:decode(CodecTests.bytes(text))
end

CodecTests.add('The codec reads the "undefined" of the server as nil', function()
    Check.equal(CodecTests.decode('d40000'), nil, 'An "undefined"')
    local value = CodecTests.decode('82a16101a162d40000')
    Check.equal(value.a, 1, 'The field "a"')
    Check.equal(value.b, nil, 'The field "b"')
end)

CodecTests.add('The codec reads a "Date" of the server as an instant', function()
    local whole = CodecTests.decode('d6ff6553f100')
    Check.equal(whole.seconds, 1700000000, 'The seconds of a whole instant')
    Check.equal(whole.nanoseconds, 0, 'The nanoseconds of a whole instant')
    local exact = CodecTests.decode('d7ff1d5353006553f100')
    Check.equal(exact.seconds, 1700000000, 'The seconds of an instant')
    Check.equal(exact.nanoseconds, 123000000, 'The nanoseconds of an instant')
end)

CodecTests.add('The codec writes an instant as the server reads a "Date"', function()
    local written = MessagePack.codec:encode(net.messagePackTimestamp(1700000000, 123000000))
    Check.equal(written, CodecTests.bytes('d7ff1d5353006553f100'), 'An instant')
end)

CodecTests.add('The codec keeps every kind of value', function()
    local codec = MessagePack.codec
    for _, value in ipairs({0, 127, 128, 65536, 4294967296, math.maxinteger, -1, -33, math.mininteger, 0.5, true, false, '', 'olá, 世界'}) do
        Check.equal(codec:decode(codec:encode(value)), value, 'A value')
    end
    local nested = codec:decode(codec:encode({list = {1, 2, 3}, inner = {name = 'x'}}))
    Check.list(nested.list, {1, 2, 3}, 'the list')
    Check.equal(nested.inner.name, 'x', 'The name')
end)

return CodecTests
