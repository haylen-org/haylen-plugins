-- Reads what a prediction needs to know of the fields of a type of the state: which fields hold numbers, the names of every field, and how the server rounds a number that it sends.
local SchemaType = require('colyseus.schema.schema-type')

local SchemaFields = {}

SchemaFields.kNotNumbers = {string = true, boolean = true, bigint64 = true, biguint64 = true}
SchemaFields.kMaxFloat32 = 3.4028235e+38
SchemaFields.kMaxSafeInteger = 2 ^ 53 - 1
SchemaFields.kFloat32Tolerance = 1e-4

-- Returns whether the field `name` of the type of `instance` holds a number that a prediction can follow, and whether the type has the field at all.
function SchemaFields.isNumeric(instance, name)
    local field = SchemaType.of(instance).fieldsByName[name]
    if field == nil then
        return false, false
    end
    local valueType = field.type
    if valueType.kind == 'quantized' then
        return true, true
    end
    return valueType.kind == 'primitive' and not SchemaFields.kNotNumbers[valueType.primitive], true
end

-- Returns the names of every field of a type in the order of their indexes.
function SchemaFields.names(schemaType)
    local names = {}
    for index = 0, SchemaType.kMaxFields - 1 do
        local field = schemaType.fields[index]
        if field ~= nil then
            names[#names + 1] = field.name
        end
    end
    return names
end

-- Returns the names of the fields of a type that hold a number, a string or a boolean, from the first field to the first gap, and the names of those that hold a number.
function SchemaFields.scalars(schemaType)
    local fields = {}
    local numeric = {}
    for index = 0, SchemaType.kMaxFields - 1 do
        local field = schemaType.fields[index]
        if field == nil then
            break
        end
        local valueType = field.type
        if valueType.kind == 'primitive' or valueType.kind == 'quantized' then
            fields[#fields + 1] = field.name
            if valueType.kind == 'quantized' or not SchemaFields.kNotNumbers[valueType.primitive] then
                numeric[#numeric + 1] = field.name
            end
        end
    end
    return fields, numeric
end

-- Returns the function that rounds a number as the field `name` of the type of `instance` travels from the server, so a prediction compares its result with what the server sends.
function SchemaFields.wireRounding(instance, name)
    local schemaType = SchemaType.of(instance)
    local field = schemaType and schemaType.fieldsByName[name]
    local primitive = field and field.type.primitive
    if primitive == 'float32' then
        return SchemaFields.toFloat32
    elseif primitive == 'number' then
        return SchemaFields.autoNumber
    end
    return SchemaFields.identity
end

function SchemaFields.toFloat32(value)
    return (string.unpack('<f', string.pack('<f', value)))
end

-- Rounds a number as a field of the type `number` travels: a number that is no whole number of 32 bits travels as a float of 32 bits when that loses less than the tolerance, and a value that is not a number travels as 0 or the largest safe integer.
function SchemaFields.autoNumber(value)
    if value ~= value then
        return 0
    end
    if value == math.huge or value == -math.huge then
        return value > 0 and SchemaFields.kMaxSafeInteger or -SchemaFields.kMaxSafeInteger
    end
    local whole = value == math.floor(value) and value >= -2 ^ 31 and value < 2 ^ 31
    if not whole and math.abs(value) <= SchemaFields.kMaxFloat32 then
        local rounded = SchemaFields.toFloat32(value)
        if math.abs(math.abs(rounded) - math.abs(value)) < SchemaFields.kFloat32Tolerance then
            return rounded
        end
    end
    return value
end

function SchemaFields.identity(value)
    return value
end

return SchemaFields
