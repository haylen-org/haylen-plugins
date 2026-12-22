-- Reads what a prediction needs to know of the fields of a type of the state: which fields hold numbers and the names of every field.
local SchemaType = require('colyseus.schema.schema-type')

local SchemaFields = {}

SchemaFields.kNotNumbers = {string = true, boolean = true, bigint64 = true, biguint64 = true}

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

return SchemaFields
