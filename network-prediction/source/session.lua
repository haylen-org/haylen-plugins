-- A prediction session runs a match of the Network Replication plugin in which every player plays its own moves at once. The authority runs the commands of the players and decides the state, and each player runs its own commands ahead of it, compares what it predicted with the state that arrives and plays the steps since then again when the two differ. This class holds what both sides share, and `Authority` and `Client` hold what each one does.
local signal = require('haylen.signal')
local networkReplication = require('network-replication')
local Authority = require('network-prediction.authority')
local Client = require('network-prediction.client')
local Options = require('network-prediction.options')
local Packet = require('network-prediction.packet')

local Session = {}
Session.__index = Session

-- The events of the session itself. Every other event is one of the session of the match.
Session.kEvents = {'joined', 'message', 'corrected'}

function Session.new(options)
    if type(options) ~= 'table' then
        error('The options of "networkPrediction.newSession" are a table, not a ' .. type(options) .. '.', 2)
    end

    local self = setmetatable({}, Session)
    self.stepFunction = Options.step(options)
    self.acceptFunction = Options.accept(options)
    self.types = Options.types(options)
    self.predictedNames = Options.predicted(options, self.types)
    Options.tolerances(options, self.types)
    self.commandSize = Options.integer(options, 'commandSize', 16, 1, 255)
    self.smoothing = Options.number(options, 'smoothing', 0.1, 0, 10)
    self.maxPrediction = Options.integer(options, 'maxPrediction', 60, 1, 240)
    self.maxRewind = Options.integer(options, 'maxRewind', 24, 0, 1024)
    self.states = Options.snapshots(options)
    Options.migration(options)

    self.number = math.random(1, 4294967295)
    self.entries = {}
    self.reader = Packet.newReader()
    self.signals = {}
    for _, name in ipairs(Session.kEvents) do
        self.signals[name] = signal.newSignal('network-prediction.' .. name)
    end
    self:openMatch(options)
    self.isAuthority = self.match.isAuthority
    self.step = 0
    self.lead = 0
    self.corrections = 0
    self.lastCorrection = 0
    self.stalled = false
    self.alpha = 0
    self.side = self.isAuthority and Authority.new(self) or Client.new(self)
    self:checkCommand()
    return self
end

-- Checks that a command fits one message of the peer. A client over a WebSocket or WebTransport learns the size of a message as it connects, and its peer answers `0` before, so the client checks it as the match starts.
function Session:checkCommand()
    local largest = self.match.peer:maxMessageSize('unreliable')
    if largest > 0 and Packet.kLeadSize + Packet.kItemSize + self.commandSize > largest then
        error(string.format('A command of the session takes up to %d bytes, which with its packet is more than the %d bytes that the peer carries in one unreliable message. Lower the option "commandSize".', self.commandSize, largest), 3)
    end
end

-- Opens the session of the match, whose hello carries what both sides of the prediction must agree on beside the data of the app.
function Session:openMatch(options)
    local settings = Options.forMatch(options)
    settings.data = {number = self.number, version = Packet.kVersion, commandSize = self.commandSize, predicted = self.predictedNames, data = options.data}
    settings.accept = function(player, asked)
        return self:accept(player, asked)
    end
    settings.step = function(step)
        if self.isAuthority then
            self.side:step(step)
        end
    end

    self.match = networkReplication.newSession(settings)
    self.match:on('message', function(event) self:readMessage(event) end)
    self.match:on('joined', function(event) self.signals.joined:emit({player = event.player, data = event.data.data}) end)
    self.match:on('away', function(event) self.side:setAway(event.player, true) end)
    self.match:on('returned', function(event) self.side:setAway(event.player, false) end)
    self.match:on('left', function(event) self.side:left(event.player) end)
    self.match:on('started', function(event)
        self:checkCommand()
        self.side:started(event)
    end)
    self.match:on('removed', function(event) self:unbind(event.object) end)
    self.match:on('ownerChanged', function(event)
        local entry = self.entries[event.object]
        if entry then
            self.side:ownerChanged(entry)
        end
    end)
end

-- Takes a player into the match when its prediction agrees with the one of the authority and the app takes it.
function Session:accept(player, asked)
    local problem = self.side:check(player, asked)
    if problem then
        return false, problem
    end
    local answer, message
    if self.acceptFunction then
        answer, message = self.acceptFunction(player, asked.data)
    end
    if answer ~= false then
        self.side:add(player, asked.number)
    end
    return answer, message
end

function Session:readMessage(event)
    if not Packet.isPacket(event.data) then
        self.signals.message:emit(event)
        return
    end
    local version, kind, number = self.reader:open(event.data)
    self.side:readPacket(event.player, version, kind, number, self.reader)
end

-- Moves the session by the seconds of a frame with the command of this player, as `session:update` describes.
function Session:update(dt, command)
    command = command or ''
    if type(command) ~= 'string' or #command > self.commandSize then
        error(string.format('The command of "session:update" is a string of at most %d bytes, the option "commandSize" of the session.', self.commandSize), 2)
    end
    self.side:update(dt, command)
    self.match:update(dt)
    if self.match.state == 'running' then
        self.side:finish(dt, command)
    end
end

function Session:on(event, fn, options)
    local listeners = self.signals[event]
    if listeners == nil then
        return self.match:on(event, fn, options)
    end
    if type(fn) ~= 'function' then
        error(string.format('The listener of "session:on" is a function, not a %s.', type(fn)), 2)
    end
    return listeners:connect(fn, {owner = options and options.owner})
end

-- Lets a target hold the fields of an object, as `session:bind` describes.
function Session:bind(object, target, fields)
    if self.match.replicator == nil or not self.match.replicator:hasObject(object) then
        error(string.format('The match has no object %s to bind.', tostring(object)), 2)
    end
    if type(target) ~= 'table' and type(target) ~= 'userdata' then
        error(string.format('The target of "session:bind" is a table or an object with the fields as properties, not a %s.', type(target)), 2)
    end

    local described = self.types[self.match.replicator:type(object)]
    local names = fields or Session.fieldsOf(described, target)
    for _, name in ipairs(names) do
        if described.byName[name] == nil then
            error(string.format('The type "%s" has no field "%s".', self.match.replicator:type(object), tostring(name)), 2)
        end
    end

    local entry = self.entries[object]
    if entry == nil then
        entry = {object = object, type = described, targets = {}, records = {}, offsets = {}, predicted = {}}
        self.entries[object] = entry
    end
    for _, name in ipairs(names) do
        entry.targets[name] = target
    end
    self.side:bound(entry)
end

-- The fields that a target holds when the app names none: every one in a table, and the ones that an object has as properties.
function Session.fieldsOf(described, target)
    local names = {}
    for _, field in ipairs(described.fields) do
        local readable, value = pcall(function() return target[field.name] end)
        if type(target) == 'table' or readable and value ~= nil then
            names[#names + 1] = field.name
        end
    end
    return names
end

function Session:unbind(object)
    local entry = self.entries[object]
    if entry then
        self.entries[object] = nil
        if self.match.replicator:hasObject(object) then
            self.match.replicator:unbind(object)
        end
        self.side:unbound(entry)
    end
end

-- Returns the value of a field to draw, as `session:view` describes.
function Session:view(object, name)
    local entry = self.entries[object]
    local field = entry and entry.targets[name] and entry.type.byName[name]
    if self.isAuthority or not field then
        return self.match.replicator:value(object, name)
    end
    return self.side:view(entry, field)
end

-- Tells whether this player predicts the object.
function Session:isPredicted(object)
    local entry = self.entries[object]
    return entry ~= nil and next(entry.predicted) ~= nil
end

-- Runs a function while the objects stand where a player saw them, as `session:rewind` describes.
function Session:rewind(player, fn)
    if type(fn) ~= 'function' then
        error(string.format('The function of "session:rewind" is a function, not a %s.', type(fn)), 2)
    end
    if not self.isAuthority then
        return fn()
    end
    return self.side:rewind(player, fn)
end

-- Returns the time in steps that a player saw as it gave the command of this step.
function Session:viewStep(player)
    if not self.isAuthority then
        return self.match.viewStep
    end
    return self.side.viewSteps[player]
end

function Session:close()
    self.match:close()
    self.side:close()
    for _, listeners in pairs(self.signals) do
        listeners:clear()
    end
end

return Session
