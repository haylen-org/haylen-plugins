-- The input of a room as its server declares it in the welcome: the description of the input schema, the times that each input stamps and the rates of the simulation, and the one handle that `room:input` makes from them.
local log = require('haylen.log')
local Reader = require('colyseus.schema.reader')
local Reflection = require('colyseus.schema.reflection')
local SchemaType = require('colyseus.schema.schema-type')
local InputHandle = require('colyseus.input.input-handle')

local RoomInput = {}
RoomInput.__index = RoomInput

RoomInput.kRenderTime = 1
RoomInput.kFixedTimestep = 2
RoomInput.kPatchRate = 4
RoomInput.kSubSteps = 8
RoomInput.kReckonTime = 16
RoomInput.kOptions = {mode = true, historySize = true, renderDelay = true, allowRewind = true}
RoomInput.kModes = {reliable = true, unreliable = true}

function RoomInput.new(room)
    return setmetatable({room = room, schemaType = nil, stampRender = false, stampReckon = false, tickRate = nil, patchRate = nil, subSteps = nil, handle = nil, options = nil, warnedOptions = false}, RoomInput)
end

-- Reads the description of the input schema in the bytes from `first` to `last`.
function RoomInput:applyReflection(bytes, first, last)
    local decoder, problem = Reflection.decode(bytes, first, last)
    if decoder == nil then
        Reader.fail(problem)
    end
    self.schemaType = SchemaType.of(decoder.state)
end

-- Reads the flags of the times that each input stamps and the rates that the server announces.
function RoomInput:applyOptions(reader)
    local flags = reader:readUint8()
    self.stampRender = flags & RoomInput.kRenderTime ~= 0
    self.stampReckon = flags & RoomInput.kReckonTime ~= 0
    if flags & RoomInput.kFixedTimestep ~= 0 then
        self.tickRate = reader:readNumber()
    end
    if flags & RoomInput.kPatchRate ~= 0 then
        self.patchRate = reader:readNumber()
    end
    if flags & RoomInput.kSubSteps ~= 0 then
        self.subSteps = reader:readNumber()
    end
end

function RoomInput:ackInput(seq)
    if self.handle == nil then
        return -1
    end
    return self.handle:ackInput(seq)
end

function RoomInput:reset()
    if self.handle ~= nil then
        self.handle:reset()
    end
end

-- Returns the handle of the input, which the first call makes with its options.
function RoomInput:getHandle(options)
    if self.handle ~= nil then
        if options ~= nil then
            self:warnIfIgnored(options)
        end
        return self.handle
    end
    if self.schemaType == nil then
        error(string.format('The Colyseus room "%s" declares no input. Its room on the server declares one with "defineInput".', self.room.name), 3)
    end
    for _, field in pairs(self.schemaType.fields) do
        if field.type.kind ~= 'primitive' and field.type.kind ~= 'quantized' then
            error(string.format('The input of the Colyseus room "%s" has the field "%s", which is no number, string or boolean, and an input holds only those.', self.room.name, field.name), 3)
        end
    end
    options = options or {}
    if options.mode ~= nil and not RoomInput.kModes[options.mode] then
        error(string.format('The option "mode" of "room:input" is "reliable" or "unreliable", not "%s".', tostring(options.mode)), 3)
    end
    if options.historySize ~= nil and (math.type(options.historySize) ~= 'integer' or options.historySize < 1) then
        error('The option "historySize" of "room:input" is a whole number from 1.', 3)
    end
    if options.renderDelay ~= nil and (type(options.renderDelay) ~= 'number' or options.renderDelay < 0) then
        error('The option "renderDelay" of "room:input" is a number of milliseconds from 0.', 3)
    end
    if options.allowRewind ~= nil and type(options.allowRewind) ~= 'function' then
        error('The option "allowRewind" of "room:input" is a function.', 3)
    end
    self.options = options
    self.handle = InputHandle.new(self.room, self.schemaType, options, {
        stampRender = self.stampRender,
        stampReckon = self.stampReckon,
        tickRate = self.tickRate,
        patchRate = self.patchRate,
        subSteps = self.subSteps,
    })
    return self.handle
end

function RoomInput:warnIfIgnored(options)
    if self.warnedOptions then
        return
    end
    local earlier = self.options
    local differs = {}
    for _, key in ipairs({'mode', 'historySize', 'renderDelay'}) do
        if options[key] ~= nil and options[key] ~= earlier[key] then
            differs[#differs + 1] = key
        end
    end
    if (options.allowRewind ~= nil) ~= (earlier.allowRewind ~= nil) then
        differs[#differs + 1] = 'allowRewind'
    end
    if #differs == 0 then
        return
    end
    self.warnedOptions = true
    log.warning(string.format('The options "%s" of "room:input" do nothing, since the first call made the input of the room with its own options.', table.concat(differs, '", "')))
end

return RoomInput
