-- Reads the values of the binary form of Colyseus schemas from a Lua string of bytes, from a position up to an end. Every number is little-endian, and every read checks that its bytes are there first, since the bytes come from a server and may be damaged. A read past the end raises a `colyseus.schema.Reader.Damaged` value, which the decoder turns into its failure.
local Reader = {}
Reader.__index = Reader

-- The value that a read past the end raises, with the sentence of the problem in `message`.
Reader.Damaged = {}
Reader.Damaged.__index = Reader.Damaged

Reader.kTwoTo64 = 2.0 ^ 64
Reader.kTwoTo32 = 2.0 ^ 32

-- The primitive types of schema fields, with the method of the reader that reads each one.
Reader.kPrimitives = {
    string = 'readString',
    number = 'readNumber',
    boolean = 'readBoolean',
    int8 = 'readInt8',
    uint8 = 'readUint8',
    int16 = 'readInt16',
    uint16 = 'readUint16',
    int32 = 'readInt32',
    uint32 = 'readUint32',
    int64 = 'readInt64',
    uint64 = 'readUint64',
    bigint64 = 'readInt64',
    biguint64 = 'readUint64',
    float32 = 'readFloat32',
    float64 = 'readFloat64',
}

-- Makes a reader of `bytes` from the position `first` up to the position `last`, both counted from 1 and included.
function Reader.new(bytes, first, last)
    return setmetatable({bytes = bytes, position = first or 1, last = last or #bytes}, Reader)
end

function Reader.fail(message)
    error(setmetatable({message = message}, Reader.Damaged), 0)
end

-- Tells whether a value raised by a read is the failure of damaged bytes.
function Reader.isDamaged(value)
    return getmetatable(value) == Reader.Damaged
end

function Reader:hasMore()
    return self.position <= self.last
end

function Reader:remaining()
    return self.last - self.position + 1
end

function Reader:peek()
    return string.byte(self.bytes, self.position)
end

function Reader:need(count)
    if self.last - self.position + 1 < count then
        Reader.fail('The bytes end in the middle of a value.')
    end
end

function Reader:unpack(format, size)
    self:need(size)
    local value = string.unpack(format, self.bytes, self.position)
    self.position = self.position + size
    return value
end

function Reader:readUint8()
    self:need(1)
    local value = string.byte(self.bytes, self.position)
    self.position = self.position + 1
    return value
end

function Reader:readInt8()
    return self:unpack('<i1', 1)
end

function Reader:readUint16()
    return self:unpack('<I2', 2)
end

function Reader:readInt16()
    return self:unpack('<i2', 2)
end

function Reader:readUint32()
    return self:unpack('<I4', 4)
end

function Reader:readInt32()
    return self:unpack('<i4', 4)
end

function Reader:readInt64()
    return self:unpack('<i8', 8)
end

-- Reads an unsigned 64-bit integer, as a Lua integer up to `math.maxinteger` and as the nearest float above it, since no Lua integer holds those.
function Reader:readUint64()
    local value = self:unpack('<i8', 8)
    if value < 0 then
        return value + Reader.kTwoTo64
    end
    return value
end

function Reader:readFloat32()
    return self:unpack('<f', 4)
end

function Reader:readFloat64()
    return self:unpack('<d', 8)
end

function Reader:readBoolean()
    return self:readUint8() > 0
end

-- Reads a string: a fixed string of up to 31 bytes, or a length of 8, 16 or 32 bits and its bytes. Bytes that are not UTF-8 end the string where they start, as the encoders of every language read it.
function Reader:readString()
    local prefix = self:readUint8()
    local length
    if prefix < 0xc0 then
        length = prefix & 0x1f
    elseif prefix == 0xd9 then
        length = self:readUint8()
    elseif prefix == 0xda then
        length = self:readUint16()
    elseif prefix == 0xdb then
        length = self:readUint32()
    else
        Reader.fail(string.format('A string starts with the byte %d, which starts no string.', prefix))
    end
    self:need(length)
    local text = string.sub(self.bytes, self.position, self.position + length - 1)
    self.position = self.position + length
    local valid, bad = utf8.len(text)
    if valid == nil then
        return string.sub(text, 1, bad - 1)
    end
    return text
end

-- Reads a number in the compact form that its first byte names: a small integer in the byte itself, or a float or an integer of the size that follows.
function Reader:readNumber()
    local prefix = self:readUint8()
    if prefix < 0x80 then
        return prefix
    elseif prefix > 0xdf then
        return prefix - 0x100
    elseif prefix == 0xca then
        return self:readFloat32()
    elseif prefix == 0xcb then
        return self:readFloat64()
    elseif prefix == 0xcc then
        return self:readUint8()
    elseif prefix == 0xcd then
        return self:readUint16()
    elseif prefix == 0xce then
        return self:readUint32()
    elseif prefix == 0xcf then
        return self:readUint64()
    elseif prefix == 0xd0 then
        return self:readInt8()
    elseif prefix == 0xd1 then
        return self:readInt16()
    elseif prefix == 0xd2 then
        return self:readInt32()
    elseif prefix == 0xd3 then
        return self:readInt64()
    end
    Reader.fail(string.format('A number starts with the byte %d, which starts no number.', prefix))
end

-- Reads a value of the primitive type `name`, one of the keys of `Reader.kPrimitives`.
function Reader:readPrimitive(name)
    return self[Reader.kPrimitives[name]](self)
end

return Reader
