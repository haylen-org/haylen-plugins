-- Reads the description of the types of a room that the server sends when the client joins, the reflection of Colyseus, and makes the decoder of the state of the room from it, so the client needs no copy of the schemas of the server. The reflection is itself a state of four fixed types, which the client decodes with the same decoder.
local Reader = require('colyseus.schema.reader')
local SchemaType = require('colyseus.schema.schema-type')
local Decoder = require('colyseus.schema.decoder')

local Reflection = {}

-- The fixed types of the reflection, with the IDs that the server gives them.
function Reflection.bootstrapTypes()
    local quantized = SchemaType.new(3)
    quantized:addField(0, 'min', SchemaType.primitive('float64'))
    quantized:addField(1, 'max', SchemaType.primitive('float64'))
    quantized:addField(2, 'bits', SchemaType.primitive('uint8'))
    quantized:addField(3, 'mode', SchemaType.primitive('uint8'))

    local field = SchemaType.new(2)
    field:addField(0, 'name', SchemaType.primitive('string'))
    field:addField(1, 'type', SchemaType.primitive('string'))
    field:addField(2, 'referencedType', SchemaType.primitive('number'))
    field:addField(3, 'childPrimitive', SchemaType.primitive('string'))
    field:addField(4, 'quantized', SchemaType.schemaValue(quantized))

    local reflectionType = SchemaType.new(1)
    reflectionType:addField(0, 'id', SchemaType.primitive('number'))
    reflectionType:addField(1, 'extendsId', SchemaType.primitive('number'))
    reflectionType:addField(2, 'fields', SchemaType.collection('array', SchemaType.schemaValue(field)))

    local reflection = SchemaType.new(0)
    reflection:addField(0, 'types', SchemaType.collection('array', SchemaType.schemaValue(reflectionType)))
    reflection:addField(1, 'rootType', SchemaType.primitive('number'))

    return {[0] = reflection, [1] = reflectionType, [2] = field, [3] = quantized}
end

-- Decodes the reflection in the bytes from `first` to `last` and returns the decoder of the state that it describes, or `nil` and the sentence of what is wrong.
function Reflection.decode(bytes, first, last)
    local types = Reflection.bootstrapTypes()
    local reflectionDecoder = Decoder.new(types, types[0])
    local decoded, problem = reflectionDecoder:decode(bytes, first, last)
    if not decoded then
        return nil, problem
    end
    local ok, result = pcall(Reflection.build, reflectionDecoder.state)
    if not ok then
        if Reader.isDamaged(result) then
            return nil, result.message
        end
        error(result, 0)
    end
    return result
end

-- Makes the types that a decoded reflection describes and the decoder of a state of its root type.
function Reflection.build(reflection)
    local descriptions = reflection.types
    if descriptions == nil or descriptions.length == 0 then
        Reader.fail('The description of the state of the room holds no types.')
    end

    local types = {}
    local byId = {}
    for _, description in descriptions:entries() do
        local id = Reflection.typeId(description.id)
        if byId[id] ~= nil then
            Reader.fail(string.format('The description of the state of the room holds the type %d twice.', id))
        end
        byId[id] = description
        types[id] = SchemaType.new(id)
    end

    for _, description in descriptions:entries() do
        local schemaType = types[Reflection.typeId(description.id)]
        local fieldIndex = 0
        for _, ancestor in ipairs(Reflection.lineage(description, byId)) do
            if ancestor.fields ~= nil then
                for _, field in ancestor.fields:entries() do
                    schemaType:addField(fieldIndex, field.name or '', Reflection.valueType(field, types))
                    fieldIndex = fieldIndex + 1
                end
            end
        end
    end

    local rootType = types[Reflection.typeId(reflection.rootType or 0)]
    if rootType == nil then
        Reader.fail('The description of the state of the room names a root type that it does not describe.')
    end
    return Decoder.new(types, rootType)
end

function Reflection.typeId(value)
    local id = math.tointeger(value)
    if id == nil or id < 0 then
        Reader.fail('The description of the state of the room names a type by an ID that is not a whole number from 0.')
    end
    return id
end

-- Returns a type and the types it extends, the farthest first, so the fields of a parent take the first indexes.
function Reflection.lineage(description, byId)
    local lineage = {description}
    local seen = {[description] = true}
    local current = description
    while current.extendsId ~= nil and byId[current.extendsId] ~= nil do
        current = byId[current.extendsId]
        if seen[current] then
            Reader.fail('The description of the state of the room holds a type that extends itself.')
        end
        seen[current] = true
        table.insert(lineage, 1, current)
    end
    return lineage
end

function Reflection.valueType(field, types)
    local quantized = field.quantized
    if quantized ~= nil then
        return SchemaType.quantized(quantized.min, quantized.max, quantized.bits, quantized.mode == 1)
    end
    if field.referencedType == nil then
        return SchemaType.primitive(field.type)
    end

    local referenced = types[field.referencedType]
    local child
    if referenced ~= nil then
        child = SchemaType.schemaValue(referenced)
    elseif field.childPrimitive ~= nil then
        child = SchemaType.primitive(field.childPrimitive)
    else
        Reader.fail(string.format('The field "%s" of the state of the room names a type that the description does not hold.', tostring(field.name)))
    end
    if field.type == 'ref' then
        if child.kind ~= 'schema' then
            Reader.fail(string.format('The field "%s" of the state of the room holds a structure of a primitive type.', tostring(field.name)))
        end
        return child
    end
    return SchemaType.collection(field.type, child)
end

return Reflection
