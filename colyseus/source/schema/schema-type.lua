-- A type of schema that the server described: its ID, its fields by their index on the wire and the metatable of its instances. An instance is a plain Lua table whose keys are the names of its fields, so `player.x` reads the field `x`, and the metatable only tells the decoder its type. The type of a value of a field is a table with its `kind`: `'primitive'` with the `primitive` name, `'schema'` with the `schema` type, `'collection'` with the `collection` kind and the type of its `child`, or `'quantized'` with the `quantized` range.
local Reader = require('colyseus.schema.reader')

local SchemaType = {}
SchemaType.__index = SchemaType

SchemaType.kCollections = {array = true, map = true, set = true, collection = true, stream = true}
SchemaType.kMaxFields = 64

function SchemaType.new(id)
    local schemaType = setmetatable({id = id, fields = {}, fieldsByName = {}, refFields = {}, meta = {}}, SchemaType)
    schemaType.meta.__schemaType = schemaType
    schemaType.meta.__name = 'colyseus.Schema'
    return schemaType
end

-- Returns the type of a schema instance, or `nil` for any other value.
function SchemaType.of(value)
    local meta = type(value) == 'table' and getmetatable(value)
    return meta and meta.__schemaType
end

function SchemaType.primitive(name)
    if Reader.kPrimitives[name] == nil then
        Reader.fail(string.format('The server describes a field of the type "%s", which this version of the plugin does not read.', tostring(name)))
    end
    return {kind = 'primitive', primitive = name}
end

function SchemaType.schemaValue(schemaType)
    return {kind = 'schema', schema = schemaType}
end

function SchemaType.collection(kind, child)
    if not SchemaType.kCollections[kind] then
        Reader.fail(string.format('The server describes a collection of the kind "%s", which this version of the plugin does not read.', tostring(kind)))
    end
    return {kind = 'collection', collection = kind, child = child}
end

-- Makes the type of a quantized number: a float that travels as an unsigned integer of `bits` bits over the range from `min` to `max`, which `wrap` turns around for an angle.
function SchemaType.quantized(min, max, bits, wrap)
    if type(min) ~= 'number' or type(max) ~= 'number' or not (max > min) then
        Reader.fail('The server describes a quantized number whose range does not run from a lower to a higher number.')
    end
    if bits ~= 8 and bits ~= 16 and bits ~= 32 then
        Reader.fail(string.format('The server describes a quantized number of %s bits, where a quantized number has 8, 16 or 32.', tostring(bits)))
    end
    local steps = 2 ^ bits
    local span
    if wrap then
        span = steps
    elseif min == -max then
        span = steps - 2
    else
        span = steps - 1
    end
    local reads = {[8] = 'readUint8', [16] = 'readUint16', [32] = 'readUint32'}
    return {kind = 'quantized', quantized = {min = min, max = max, bits = bits, wrap = wrap and true or false, range = max - min, span = span, read = reads[bits]}}
end

-- Reads a quantized number and returns its float, which every language computes to the same bits.
function SchemaType.readQuantized(reader, quantized)
    local value = reader[quantized.read](reader)
    return quantized.min + (value / quantized.span) * quantized.range
end

function SchemaType:addField(index, name, valueType)
    if index >= SchemaType.kMaxFields then
        Reader.fail(string.format('The server describes a type with more than %d fields.', SchemaType.kMaxFields))
    end
    local field = {index = index, name = name, type = valueType}
    self.fields[index] = field
    self.fieldsByName[name] = field
    if valueType.kind == 'schema' or valueType.kind == 'collection' then
        self.refFields[#self.refFields + 1] = field
    end
end

function SchemaType:newInstance()
    return setmetatable({}, self.meta)
end

return SchemaType
