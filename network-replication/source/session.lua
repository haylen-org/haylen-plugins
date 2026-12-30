-- A replication session runs a match in which one player, the authority, decides the state and every other player shows it. The session carries the packets of a state replicator of the engine over the peer of the match, keeps the steps of every player on the clock of the authority, takes players in and lets them go, and carries the calls that a state has no place for, such as the sound of a shot. This class holds what both sides share, and `Authority` and `Client` hold what each one does.
local net = require('haylen.net')
local signal = require('haylen.signal')
local Authority = require('network-replication.authority')
local Client = require('network-replication.client')
local Options = require('network-replication.options')
local Packet = require('network-replication.packet')

local Session = {}
Session.__index = Session

Session.kEvents = {'started', 'joined', 'away', 'returned', 'left', 'refused', 'created', 'removed', 'ownerChanged', 'changed', 'migrated', 'ended', 'message'}
Session.kListenOptions = {owner = true}
Session.kCallOptions = {object = true, arguments = true, player = true}
Session.kMaxPacket = 1100
Session.kLargestPacket = 65535

-- The most steps that a plugin which sends commands to the authority, such as Network Prediction, sends them ahead by the clock of the session.
Session.kMaxInputDelay = 240

-- Makes a session for the peer of the match, as `networkReplication.newSession` describes.
function Session.new(options)
    Options.checkKeys(options, Options.kSession, 'networkReplication.newSession', 3)

    local peer = options.peer
    if type(peer) ~= 'table' and type(peer) ~= 'userdata' then
        error('The option "peer" of "networkReplication.newSession" is the peer of the match, such as one of "net.newPeer", not a ' .. type(peer) .. '.', 2)
    end

    local self = setmetatable({}, Session)
    self.peer = peer
    self.authority = Options.authority(options, peer)
    self.isAuthority = self.authority ~= nil and self.authority == peer.localPlayer
    self.migration = Options.migration(options, peer)
    self.isMigrating = false
    self.stepFunction = Options.callback(options, 'step', 'the function that runs one step of this player')
    self.acceptFunction = Options.callback(options, 'accept', 'the function that takes a player into the match')
    self.data = options.data
    self.sendInterval = Options.integer(options, 'sendInterval', 2, 1, 10)
    self.bytesPerStep = Options.number(options, 'bytesPerStep', 0, 0, 65535)
    self.timeout = Options.positive(options, 'timeout', 5, 3600)
    self.returnTime = Options.number(options, 'returnTime', 60, 0, 3600)
    self.minViewDelay = Options.number(options, 'minViewDelay', 0, 0, 1000)
    self.maxViewDelay = Options.number(options, 'maxViewDelay', math.max(30, self.minViewDelay), self.minViewDelay, 1000)
    self.calls, self.callsByName, self.callsText = Options.calls(options)

    local history = Options.integer(options, 'history', 64, 64, 1024)
    if self.maxViewDelay >= history then
        error(string.format('The players show the state up to %g steps late, and the session keeps %d steps of it. Raise the option "history" or lower "maxViewDelay".', self.maxViewDelay, history), 2)
    end
    self.packetSize = Options.integer(options, 'packetSize', nil, 1, Session.kLargestPacket)
    self.stateOptions = {
        types = options.types,
        packetSize = self.packetSize or Session.kMaxPacket,
        history = history,
        extrapolation = Options.number(options, 'extrapolation', math.max(6, 3 * self.sendInterval), 0, 1000),
        maxObjects = Options.integer(options, 'maxObjects', 16384, 1, 65536),
    }
    self:fitPackets()
    self.clock = net.newMatchClock({stepRate = Options.positive(options, 'stepRate', 60, 1000), maxInputDelay = Session.kMaxInputDelay})

    self.reached = {}
    for _, player in ipairs(Options.players(options)) do
        self.reached[player] = true
    end
    self.reader = Packet.newReader()
    self.outgoing = {}
    self.time = 0

    self.signals = {}
    for _, name in ipairs(Session.kEvents) do
        self.signals[name] = signal.newSignal('network-replication.' .. name)
    end
    self.callSignals = {}
    for _, call in ipairs(self.calls) do
        self.callSignals[call.name] = signal.newSignal('network-replication.call.' .. call.name)
    end

    self.state = 'waiting'
    self.step = 0
    self.viewStep = 0
    self.viewDelay = 0
    self.roundTrip = 0
    self.side = self.isAuthority and Authority.new(self) or Client.new(self)
    return self
end

-- Fits the packets of the state into one message of the peer. A client over a WebSocket or WebTransport learns the size of a message as it connects, and its peer answers `0` before, so the client fits them again as it joins the match.
function Session:fitPackets()
    local carried = self.peer:maxMessageSize('unreliable')
    if carried == 0 then
        return
    end

    local room = carried - Packet.kHeaderSize
    if self.packetSize and self.packetSize > room then
        error(string.format('The option "packetSize" of "networkReplication.newSession" is an integer from 1 to %d, what the peer carries.', room), 3)
    end
    self.stateOptions.packetSize = self.packetSize or math.min(Session.kMaxPacket, room)
end

-- What two players must agree on before one takes the other into the match, with the way in which the match finds its next authority: none, the order of the players or the function of the app.
function Session:agreed(hash)
    local migration = self.migration and (self.migration == true and 1 or 2) or 0
    return {hash = hash, stepRate = self.clock.stepRate, sendInterval = self.sendInterval, maxObjects = self.stateOptions.maxObjects, migration = migration, calls = self.callsText}
end

-- Ends the match for this player, which hears why.
function Session:finish(reason, message)
    self.state = 'ended'
    self.isMigrating = false
    self.outgoing = {}
    self.signals.ended:emit({reason = reason, message = message})
end

-- Goes on as the authority of the match after the one before left it, with the players that it had.
function Session:takeOver(earlier, players, reason, message)
    self.authority = self.peer.localPlayer
    self.isAuthority = true
    self.isMigrating = false
    self.viewDelay = 0
    self.roundTrip = 0
    self.side = Authority.takeOver(self, earlier, players, reason, message)
end

-- Tells the app that this player decides the match and that the earlier authority left it, with the reason and the sentence that say why.
function Session:tellTakeOver(earlier, reason, message)
    if self.state == 'running' then
        self.signals.migrated:emit({authority = self.authority, earlier = earlier})
    end
    if self.state == 'running' then
        self.signals.left:emit({player = earlier, reason = reason, message = message})
    end
end

-- Moves the session by the seconds of a frame, as `session:update` describes.
function Session:update(dt)
    if self.state == 'ended' then
        error('The replication session ended. Make a new session for the next match.', 2)
    end
    if type(dt) ~= 'number' or dt ~= dt or dt < 0 or dt == math.huge then
        error('The seconds of "session:update" are a finite number of 0 or more.', 2)
    end

    self.time = self.time + dt
    self:receive()
    if self.state ~= 'ended' then
        self.side:update(dt)
    end
end

-- Listens to an event of the session and returns its `Connection`.
function Session:on(event, fn, options)
    return self:connect(self.signals[event], fn, options, 'session:on', 'The replication session has no event "' .. tostring(event) .. '". Its events are "' .. table.concat(Session.kEvents, '", "') .. '".')
end

-- Listens to a call of the match and returns its `Connection`.
function Session:onCall(name, fn, options)
    return self:connect(self.callSignals[name], fn, options, 'session:onCall', self:unknownCall(name))
end

function Session:connect(listeners, fn, options, method, missing)
    if listeners == nil then
        error(missing, 2)
    end
    if type(fn) ~= 'function' then
        error(string.format('The listener of "%s" is a function, not a %s.', method, type(fn)), 2)
    end
    if options ~= nil then
        Options.checkKeys(options, Session.kListenOptions, method, 3)
    end
    return listeners:connect(fn, {owner = options and options.owner})
end

function Session:unknownCall(name)
    return 'The replication session has no call "' .. tostring(name) .. '". Name it in the option "calls" of "networkReplication.newSession" on every machine.'
end

-- Makes a call of the match, which leaves with the next update, as `session:call` describes.
function Session:call(name, options)
    local call = self.callsByName[name]
    if call == nil then
        error(self:unknownCall(name), 2)
    end
    options = options or {}
    Options.checkKeys(options, Session.kCallOptions, 'session:call', 3)
    if self.state ~= 'running' then
        error('The match of the replication session does not run, so nobody hears a call. Call after the event "started".', 2)
    end

    local object = options.object
    if object == nil and call.caller == 'owner' then
        error(string.format('The call "%s" belongs to the owner of an object, so it needs the option "object".', name), 2)
    end
    if object ~= nil and not self.replicator:hasObject(object) then
        error(string.format('The match has no object %s for the call "%s".', tostring(object), name), 2)
    end

    local arguments = options.arguments == nil and '' or net.encodeMessagePack(options.arguments)
    local size = #Packet.callBody(0, 0, 0, arguments) + Packet.kHeaderSize
    local largest = self.peer:maxMessageSize(call.channel.channel)
    if size > largest then
        error(string.format('The call "%s" takes %d bytes with its arguments, and the peer carries %d in one message. Send less.', name, size, largest), 2)
    end

    local problem = self.side:call(call, object, options.player, arguments)
    if problem then
        error(problem, 2)
    end
end

-- Drops a player from the match and ends its connection, which only the authority does.
function Session:disconnect(player)
    if not self.isAuthority then
        error('Only the authority of a replication session disconnects a player.', 2)
    end
    if not self.side:hasPlayer(player) then
        error(string.format('The player %s is not in the match.', tostring(player)), 2)
    end
    self.side:drop(player, 'disconnected')
end

-- Returns the list of the IDs of the other players that this one shares the match with.
function Session:players()
    return self.side:getPlayers()
end

-- Returns the list of the IDs of the players that lost the connection or went silent, and that the match waits for.
function Session:awayPlayers()
    return self.side:getAwayPlayers()
end

-- Tells the app that the match waits for a player.
function Session:tellAway(player)
    self.signals.away:emit({player = player, returnTime = self.returnTime})
end

-- The sentence about a player whose time to come back ran out.
function Session:describeLoss(player)
    return string.format('The player %d did not come back within %g seconds.', player, self.returnTime)
end

-- Ends the session without telling the other players, who hear the peer leave once the app closes it.
function Session:close()
    self.state = 'ended'
    self.outgoing = {}
    for _, listeners in pairs(self.signals) do
        listeners:clear()
    end
    for _, listeners in pairs(self.callSignals) do
        listeners:clear()
    end
end

-- Reads what reached the peer since the last update: the players that joined or left, the packets of the session, and the other messages, which the session hands the app through its event `message`.
function Session:receive()
    local events = self.peer:receive()

    -- A send to a player that left is an error, so the session knows who left before it answers any packet.
    for _, event in ipairs(events) do
        self.reached[event.player] = event.kind ~= 'left' or nil
    end

    for _, event in ipairs(events) do
        if event.kind == 'received' and not Packet.isPacket(event.data) then
            self.signals.message:emit(event)
        elseif self.state ~= 'ended' then
            self:readEvent(event)
        end
    end
end

function Session:readEvent(event)
    if event.kind == 'joined' then
        self.side:joined(event.player, event.returned)
    elseif event.kind == 'left' then
        self.side:left(event.player, event.mayReturn)
    else
        self.side:readPacket(event.player, event.data)
    end
end

-- Sends a packet to a player that the peer still reaches.
function Session:send(player, data, channel)
    if self.reached[player] then
        self.peer:send(player, data, channel)
    end
end

-- Hands the replicator a packet, and tells whether it was one that a replicator of the same types wrote.
function Session:readState(player, bytes)
    local read, failure = pcall(self.replicator.read, self.replicator, player, bytes)
    if read then
        return true
    end
    if type(failure) == 'string' or failure.code ~= 'badData' then
        error(failure, 0)
    end
    return false
end

-- Reads a value that another player sent, whose empty bytes mean no value, and tells whether the bytes held one.
function Session:decode(bytes)
    if bytes == '' then
        return true, nil
    end
    return pcall(net.decodeMessagePack, bytes)
end

-- Sends every packet of the replicator for a player.
function Session:sendState(player, number)
    local bytes = self.replicator:write(player)
    while bytes do
        self:send(player, Packet.state(number, bytes), Packet.kUnreliable)
        bytes = self.replicator:write(player)
    end
end

-- Hands the listeners of a call what a player asked for.
function Session:hear(call, player, object, arguments, step)
    self.callSignals[call.name]:emit({player = player, object = object, arguments = arguments, step = step})
end

return Session
