-- Lua API of the Colyseus plugin, which an app loads with `require('colyseus')`. It joins the rooms of a Colyseus server, decodes their state from the binary form of its schemas, with no copy of the schemas of the server, and calls the listeners of its changes.
local async = require('async')
local Client = require('colyseus.client')
local Protocol = require('colyseus.protocol')
local Room = require('colyseus.room')
local Reflection = require('colyseus.schema.reflection')
local Decoder = require('colyseus.schema.decoder')
local Callbacks = require('colyseus.schema.callbacks')
local Predict = require('colyseus.predict.predict')
local Drift = require('colyseus.predict.drift')
local PredictedEventChannel = require('colyseus.predict.predicted-event-channel')

local colyseus = {}
local Sources = {}

-- The codes with which a room closes, by name, such as `colyseus.CloseCode.consented`.
colyseus.CloseCode = Protocol.kCloseCodes

-- The codes of the errors of the server, by name, such as `colyseus.ErrorCode.matchmakeNoHandler`.
colyseus.ErrorCode = Protocol.kErrorCodes

-- The steps after the input of a step that a predicted event of a rollback waits for its confirmation by default.
colyseus.defaultGraceTicks = PredictedEventChannel.kDefaultGraceTicks

-- Makes a client of the server at `endpoint`, as the README describes.
function colyseus.newClient(endpoint, options)
    if endpoint ~= nil and type(endpoint) ~= 'string' and type(endpoint) ~= 'table' then
        error(string.format('The endpoint of "colyseus.newClient" is an address or a table of settings, not a %s.', type(endpoint)), 2)
    end
    return Client.new(endpoint, options)
end

-- Measures every endpoint and resolves with the client of the one with the lowest latency, or fails with the code `unreachable` when none answers.
function colyseus.selectByLatencyAsync(endpoints, clientOptions, latencyOptions)
    if type(endpoints) ~= 'table' or #endpoints == 0 then
        error('The function "colyseus.selectByLatencyAsync" takes a list of one endpoint or more.', 2)
    end
    local clients = {}
    local measures = {}
    for index, endpoint in ipairs(endpoints) do
        clients[index] = colyseus.newClient(endpoint, clientOptions)
        measures[index] = clients[index]:latencyAsync(latencyOptions)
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

-- Returns the listeners of the changes of the state of a room or a decoder, the same object every time.
function colyseus.callbacks(source)
    return Sources.callbacks(source, 'colyseus.callbacks', 3)
end

-- Makes the prediction of the state of a room or a decoder, which smooths the fields of its instances between the patches of the server, as the README describes.
function colyseus.newPredict(source, options)
    local callbacks = Sources.callbacks(source, 'colyseus.newPredict', 3)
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
function Sources.callbacks(source, name, level)
    local decoder = source
    if getmetatable(source) == Room then
        decoder = source.decoder
        if decoder == nil then
            error(string.format('The room has no state yet. Call "%s" once the join resolved.', name), level)
        end
    end
    if getmetatable(decoder) ~= Decoder then
        error(string.format('The function "%s" takes a room or a decoder of "colyseus.newDecoder", not a %s.', name, type(source)), level)
    end
    if decoder.callbacks == nil then
        decoder.callbacks = Callbacks.new(decoder)
    end
    return decoder.callbacks
end

return colyseus
