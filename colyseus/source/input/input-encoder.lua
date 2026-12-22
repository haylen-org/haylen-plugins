-- The encoder of the input of a room: the changes of the fields of a flat schema of numbers, strings and booleans since the last send, in the binary form of the schemas, written field by field into one byte writer of `haylen.collections`. An unreliable input carries the last `historySize` changes in every packet, so the server rebuilds an input whose packet was lost from the packet after it.
local collections = require('haylen.collections')
local Protocol = require('colyseus.protocol')

local InputEncoder = {}
InputEncoder.__index = InputEncoder

InputEncoder.kAdd = 128
InputEncoder.kDelete = 64
InputEncoder.kIntegers = {
    int8 = {'writeI8', 'a whole number from -128 to 127', -0x80, 0x7f},
    uint8 = {'writeU8', 'a whole number from 0 to 255', 0, 0xff},
    int16 = {'writeI16', 'a whole number from -32768 to 32767', -0x8000, 0x7fff},
    uint16 = {'writeU16', 'a whole number from 0 to 65535', 0, 0xffff},
    int32 = {'writeI32', 'a whole number from -2147483648 to 2147483647', -0x80000000, 0x7fffffff},
    uint32 = {'writeU32', 'a whole number from 0 to 4294967295', 0, 0xffffffff},
    int64 = {'writeI64', 'a whole number', math.mininteger, math.maxinteger},
    uint64 = {'writeU64', 'a whole number from 0', 0, math.maxinteger},
    bigint64 = {'writeI64', 'a whole number', math.mininteger, math.maxinteger},
    biguint64 = {'writeU64', 'a whole number from 0', 0, math.maxinteger},
}
InputEncoder.kQuantizedWriters = {[8] = 'writeU8', [16] = 'writeU16', [32] = 'writeU32'}

-- Makes the encoder of the fields of `schemaType` for the input `data`, a plain table whose keys are the names of the fields.
function InputEncoder.new(schemaType, data, mode, historySize)
    local fields = {}
    for index = 0, #schemaType.fields do
        local field = schemaType.fields[index]
        if field ~= nil then
            fields[#fields + 1] = field
        end
    end
    return setmetatable({
        fields = fields,
        data = data,
        mode = mode,
        historySize = mode == 'unreliable' and historySize or 1,
        sent = {},
        slots = {},
        seq = 0,
        writer = collections.newByteWriter(),
    }, InputEncoder)
end

-- Returns the bytes of the changes since the last call, with the earlier changes of the ring of an unreliable input.
function InputEncoder:encode()
    local delta = self:produceDelta()
    if self.mode == 'reliable' then
        return delta
    end
    self.seq = self.seq + 1
    local slots = self.slots
    slots[#slots + 1] = delta
    if #slots > self.historySize then
        table.remove(slots, 1)
    end
    local writer = self.writer
    writer:clear()
    Protocol.writeNumber(writer, self.seq - #slots + 1)
    for _, slot in ipairs(slots) do
        Protocol.writeNumber(writer, #slot)
        writer:writeBytes(slot)
    end
    return writer:toString()
end

function InputEncoder:produceDelta()
    local writer = self.writer
    writer:clear()
    local changed = {}
    local sent = self.sent
    for _, field in ipairs(self.fields) do
        local value = self.data[field.name]
        if value ~= sent[field.name] then
            if value == nil then
                writer:writeU8(field.index | InputEncoder.kDelete)
            else
                InputEncoder.checkValue(field, value)
                writer:writeU8(field.index | InputEncoder.kAdd)
                InputEncoder.writeValue(writer, field, value)
            end
            changed[#changed + 1] = field.name
        end
    end
    for _, name in ipairs(changed) do
        sent[name] = self.data[name]
    end
    return writer:toString()
end

-- Raises for a value that the type of its field cannot hold.
function InputEncoder.checkValue(field, value)
    local valueType = field.type
    if valueType.kind == 'quantized' then
        InputEncoder.expect(field, type(value) == 'number', 'a number')
        return
    end
    local primitive = valueType.primitive
    if primitive == 'string' then
        InputEncoder.expect(field, type(value) == 'string', 'a string')
    elseif primitive == 'boolean' then
        InputEncoder.expect(field, type(value) == 'boolean', 'a boolean')
    elseif primitive == 'number' or primitive == 'float32' or primitive == 'float64' then
        InputEncoder.expect(field, type(value) == 'number', 'a number')
    else
        local integer = InputEncoder.kIntegers[primitive]
        local whole = math.tointeger(value)
        InputEncoder.expect(field, whole ~= nil and whole >= integer[3] and whole <= integer[4], integer[2])
    end
end

-- Writes a value of a field that `checkValue` accepted.
function InputEncoder.writeValue(writer, field, value)
    local valueType = field.type
    if valueType.kind == 'quantized' then
        local quantized = valueType.quantized
        writer[InputEncoder.kQuantizedWriters[quantized.bits]](writer, InputEncoder.quantize(quantized, value))
        return
    end
    local primitive = valueType.primitive
    if primitive == 'string' then
        Protocol.writeString(writer, value)
    elseif primitive == 'boolean' then
        writer:writeU8(value and 1 or 0)
    elseif primitive == 'number' then
        Protocol.writeNumber(writer, value)
    elseif primitive == 'float32' then
        writer:writeF32(value)
    elseif primitive == 'float64' then
        writer:writeF64(value)
    else
        writer[InputEncoder.kIntegers[primitive][1]](writer, math.tointeger(value))
    end
end

function InputEncoder.expect(field, valid, what)
    if not valid then
        error(string.format('The field "%s" of the input is %s.', field.name, what), 0)
    end
end

-- Returns the integer of a quantized number, as every language computes it.
function InputEncoder.quantize(quantized, value)
    if quantized.wrap then
        if value ~= value or value == math.huge or value == -math.huge then
            return 0
        end
        local angle = math.fmod(value - quantized.min, quantized.range)
        if angle < 0 then
            angle = angle + quantized.range
        end
        return math.floor(angle / quantized.range * quantized.span + 0.5) % quantized.span
    end
    if value ~= value then
        return 0
    end
    local clamped = math.max(quantized.min, math.min(quantized.max, value))
    return math.floor((clamped - quantized.min) / quantized.range * quantized.span + 0.5)
end

-- Starts again from no input, so the next encode writes every field that holds a value.
function InputEncoder:reset()
    self.slots = {}
    self.sent = {}
end

-- Returns a copy of the values of the fields that the last encode wrote.
function InputEncoder:copy()
    local copy = {}
    for name, value in pairs(self.sent) do
        copy[name] = value
    end
    return copy
end

return InputEncoder
