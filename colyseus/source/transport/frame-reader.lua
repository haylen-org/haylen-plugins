-- Finds the messages in the bytes of a WebTransport connection, where each one follows its length, a number in the compact form of the schemas. The bytes of a stream arrive in pieces of any size, so the reader keeps the start of a message until its end arrives.
local FrameReader = {}
FrameReader.__index = FrameReader

-- The largest message in bytes, as the largest one that the WebSocket of the engine takes, so a damaged length never takes the memory of the device.
FrameReader.kMaxSize = 16777216

-- The numbers of a length of 128 or more, by the byte in front of them.
FrameReader.kNumbers = {[0xcc] = '<I1', [0xcd] = '<I2', [0xce] = '<I4', [0xcf] = '<I8'}

function FrameReader.new()
    return setmetatable({pieces = {}, size = 0, needed = 1}, FrameReader)
end

-- Takes the bytes that arrived and returns the list of the messages that they complete, with a sentence as the second value when what follows them is no message, after which the reader takes nothing more.
function FrameReader:push(bytes)
    local frames = {}
    self.pieces[#self.pieces + 1] = bytes
    self.size = self.size + #bytes
    if self.size < self.needed then
        return frames
    end

    local data = table.concat(self.pieces)
    local position = 1
    local needed = 1
    while position <= #data do
        local headSize, length = FrameReader.readLength(data, position)
        if headSize == nil then
            return frames, 'The Colyseus server sent bytes that hold no message.'
        end
        if length ~= nil and (length < 0 or length > FrameReader.kMaxSize) then
            return frames, string.format('The Colyseus server sent a message larger than the %d bytes that the plugin takes.', FrameReader.kMaxSize)
        end
        needed = headSize + (length or 0)
        if #data - position + 1 < needed then
            break
        end
        frames[#frames + 1] = string.sub(data, position + headSize, position + needed - 1)
        position = position + needed
        needed = 1
    end

    self.pieces = {string.sub(data, position)}
    self.size = #data - position + 1
    self.needed = needed
    return frames
end

-- Returns the messages of a datagram, which arrives whole, with a sentence as the second value when the datagram holds anything else.
function FrameReader.split(datagram)
    local reader = FrameReader.new()
    local frames, problem = reader:push(datagram)
    if problem == nil and reader.size > 0 then
        problem = 'The Colyseus server sent a datagram that ends inside a message.'
    end
    return frames, problem
end

-- Reads the length at `position` and returns the size of its bytes and the length, without the length while its bytes did not all arrive, or `nil` when no length starts there.
function FrameReader.readLength(data, position)
    local first = string.byte(data, position)
    if first < 0x80 then
        return 1, first
    end
    local number = FrameReader.kNumbers[first]
    if number == nil then
        return nil
    end
    local headSize = 1 + string.packsize(number)
    if #data - position + 1 < headSize then
        return headSize, nil
    end
    return headSize, (string.unpack(number, data, position + 1))
end

return FrameReader
