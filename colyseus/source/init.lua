-- Lua API of the Colyseus plugin, which an app loads with `require('colyseus')`, with the names and the signatures of the official SDK. It joins the rooms of a Colyseus server, decodes their state from the binary form of its schemas, with no copy of the schemas of the server, and calls the listeners of its changes. Every call that waits returns a promise that a task awaits with `:await()`, and every time is in milliseconds.
local async = require('async')
local Client = require('colyseus.client')
local MessagePack = require('colyseus.message-pack')
local Protocol = require('colyseus.protocol')
local Room = require('colyseus.room')
local Reflection = require('colyseus.schema.reflection')
local Decoder = require('colyseus.schema.decoder')
local Callbacks = require('colyseus.schema.callbacks')
local Predict = require('colyseus.predict.predict')
local Drift = require('colyseus.predict.drift')
local PredictedEventChannel = require('colyseus.predict.predicted-event-channel')

local colyseus = {}

-- The client, as `Client` of the SDK: `colyseus.Client.new(endpoint, options)` makes one and `colyseus.Client.selectByLatency` picks the endpoint with the lowest latency.
colyseus.Client = {VERSION = Client.VERSION, new = Client.new}

-- The room, whose `defaultRequestTimeout` in milliseconds the app may change, as `Room.defaultRequestTimeout` of the SDK.
colyseus.Room = Room

-- The listeners of the changes of a state, as `Callbacks` of the SDK.
colyseus.Callbacks = {}

-- The prediction of a state, as `Predict` of the SDK.
colyseus.Predict = {}

-- The description of the types of a state, as `Reflection` of the SDK.
colyseus.Reflection = {}

-- The codes with which a room closes, by name, such as `colyseus.CloseCode.consented`.
colyseus.CloseCode = Protocol.kCloseCodes

-- The codes of the errors of the server, by name, such as `colyseus.ErrorCode.matchmakeNoHandler`.
colyseus.ErrorCode = Protocol.kErrorCodes

-- The steps after the input of a step that a predicted event of a rollback waits for its confirmation by default, as `DEFAULT_GRACE_TICKS` of the SDK.
colyseus.DEFAULT_GRACE_TICKS = PredictedEventChannel.kDefaultGraceTicks

-- Measures every endpoint and resolves with the client of the one with the lowest latency, or fails with the code `unreachable` when none answers.
function colyseus.Client.selectByLatency(endpoints, clientOptions, latencyOptions)
    if type(endpoints) ~= 'table' or #endpoints == 0 then
        error('The function "colyseus.Client.selectByLatency" takes a list of one endpoint or more.', 2)
    end
    local clients = {}
    local measures = {}
    for index, endpoint in ipairs(endpoints) do
        clients[index] = Client.new(endpoint, clientOptions)
        measures[index] = clients[index]:getLatency(latencyOptions)
    end
    return async.promise(function()
        local results = async.allSettled(measures):await()
        local best
        local bestLatency = math.huge
        for index, result in ipairs(results) do
            if result.ok and result.value < bestLatency then
                best = clients[index]
                bestLatency = result.value
            end
        end
        if best == nil then
            error({code = 'unreachable', message = 'None of the Colyseus servers answered the measure of their latency.'}, 0)
        end
        return best
    end)
end

-- Makes the decoder of a state from the bytes of the description of its types that the server sends, as the README describes.
function colyseus.Reflection.decode(reflection)
    if type(reflection) ~= 'string' then
        error(string.format('The description of a state is a string of bytes, not a %s.', type(reflection)), 2)
    end
    local decoder, problem = Reflection.decode(reflection)
    if decoder == nil then
        error('The description of the state is damaged. ' .. problem, 2)
    end
    return decoder
end

-- Returns the listeners of the changes of the state of a room or a decoder, the same object every time.
function colyseus.Callbacks.get(source)
    return colyseus.callbacksOf(source, 'colyseus.Callbacks.get', 3)
end

-- Makes the prediction of the state of a room or a decoder, which smooths the fields of its instances between the patches of the server, as the README describes.
function colyseus.Predict.get(source, options)
    local callbacks = colyseus.callbacksOf(source, 'colyseus.Predict.get', 3)
    return Predict.new(callbacks, getmetatable(source) == Room and source or nil, options)
end

-- Returns `matched`, `jitter` or `diverging` for the `drift` of a rollback against a tolerance, as the README describes.
function colyseus.classifyDrift(drift, tolerance)
    if type(drift) ~= 'table' or type(drift.ema) ~= 'number' or type(drift.peak) ~= 'number' then
        error('The function "colyseus.classifyDrift" takes the "drift" of a rollback.', 2)
    end
    if tolerance ~= nil and type(tolerance) ~= 'number' then
        error(string.format('The tolerance of "colyseus.classifyDrift" is a number, not a %s.', type(tolerance)), 2)
    end
    return Drift.classify(drift, tolerance)
end

-- Returns the callbacks of the decoder of a room or of a decoder, raising a sentence that names the function `name` at the caller `level` levels up.
function colyseus.callbacksOf(source, name, level)
    local decoder = source
    if getmetatable(source) == Room then
        decoder = source.decoder
        if decoder == nil then
            error(string.format('The room has no state yet. Call "%s" once the join resolved.', name), level)
        end
    end
    if getmetatable(decoder) ~= Decoder then
        error(string.format('The function "%s" takes a room or a decoder of "colyseus.Reflection.decode", not a %s.', name, type(source)), level)
    end
    if decoder.callbacks == nil then
        decoder.callbacks = Callbacks.new(decoder)
    end
    return decoder.callbacks
end

MessagePack.install()

return colyseus
