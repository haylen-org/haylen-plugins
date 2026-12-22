-- Lua API of the Colyseus plugin, which an app loads with `require('colyseus')`. It decodes the state of a Colyseus room from the binary form of its schemas, with no copy of the schemas of the server, and calls the listeners of its changes.
local Reflection = require('colyseus.schema.reflection')
local Decoder = require('colyseus.schema.decoder')
local Callbacks = require('colyseus.schema.callbacks')

local colyseus = {}

-- Makes the decoder of a state from the bytes of the description of its types that the server sends, as the README describes.
function colyseus.newDecoder(reflection)
    if type(reflection) ~= 'string' then
        error(string.format('The description of a state is a string of bytes, not a %s.', type(reflection)), 2)
    end
    local decoder, problem = Reflection.decode(reflection)
    if decoder == nil then
        error('The description of the state is damaged. ' .. problem, 2)
    end
    return decoder
end

-- Returns the listeners of the changes of the state of a decoder, the same object every time.
function colyseus.callbacks(decoder)
    if getmetatable(decoder) ~= Decoder then
        error(string.format('The function "colyseus.callbacks" takes a decoder of "colyseus.newDecoder", not a %s.', type(decoder)), 2)
    end
    if decoder.callbacks == nil then
        decoder.callbacks = Callbacks.new(decoder)
    end
    return decoder.callbacks
end

return colyseus
