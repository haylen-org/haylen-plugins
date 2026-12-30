-- A rollback session runs one simulation on every player of a match. Each player runs the steps at once with the commands it has, predicts the commands of the others that have not arrived, and when a late command differs from its prediction it takes back the snapshot of that step and plays the steps from there again. The players send each other their commands with every update over the unreliable channel, each packet repeating the commands that the other player has not acknowledged, so a lost packet costs no round trip. The first player keeps the time of the match, and the others follow its clock through pings. The players compare the hash of the state of a confirmed step from time to time, so a desync names the parts that differ.
local net = require('haylen.net')
local signal = require('haylen.signal')
local snapshots = require('haylen.snapshots')
local Packet = require('network-rollback.packet')

local Session = {}
Session.__index = Session

Session.kOptions = {peer = true, players = true, step = true, stepRate = true, minInputDelay = true, maxInputDelay = true, maxPrediction = true, commandSize = true, hashInterval = true, desync = true, timeout = true, returnTime = true, snapshots = true}
Session.kEvents = {started = true, away = true, returned = true, stalled = true, resumed = true, desync = true, ended = true, message = true, joined = true, left = true}
Session.kListenOptions = {owner = true}
Session.kDesync = {report = true, ['end'] = true}
Session.kAppStates = {}
Session.kMaxPlayers = 64
Session.kMaxInputDelay = 30
Session.kMaxPrediction = 60
Session.kMaxCommandSize = 4096
Session.kMaxSteps = 1024
Session.kPingInterval = 0.2
Session.kMaxCatchUp = 8
Session.kStallNotice = 0.25
Session.kReturnTime = 60
Session.kHashesKept = 8
Session.kUnreliable = {channel = 'unreliable'}
Session.kReliable = {channel = 'reliableOrdered'}

-- Checks that a table of options names only known keys, raising at the caller `level` levels up.
function Session.checkKeys(options, known, name, level)
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), level)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', level)
        end
    end
end

-- Reads an integer option within its bounds, or its default.
function Session.integer(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if math.type(value) ~= 'integer' or value < low or value > high then
        error(string.format('The option "%s" of "networkRollback.newSession" is an integer from %d to %d.', key, low, high), 3)
    end
    return value
end

-- Reads a number option above `low` and at most `high`, or its default.
function Session.number(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if type(value) ~= 'number' or value ~= value or value <= low or value > high then
        error(string.format('The option "%s" of "networkRollback.newSession" is a number above %g and at most %g.', key, low, high), 3)
    end
    return value
end

-- Reads the seconds that the match waits for a player that lost the connection, where `0` waits for nobody.
function Session.readReturnTime(value)
    if value == nil then
        return Session.kReturnTime
    end
    if type(value) ~= 'number' or not (value >= 0 and value <= 3600) then
        error('The option "returnTime" of "networkRollback.newSession" is a number from 0 to 3600.', 3)
    end
    return value
end

-- Reads the IDs of the players of the match, the same list in the same order on every machine.
function Session.readPlayers(players)
    if type(players) ~= 'table' or #players < 1 or #players > Session.kMaxPlayers then
        error(string.format('The option "players" of "networkRollback.newSession" is a list of 1 to %d IDs of the players of the peer, in the same order on every machine.', Session.kMaxPlayers), 3)
    end
    local ids = {}
    local slots = {}
    for slot, id in ipairs(players) do
        if math.type(id) ~= 'integer' or id < 1 or slots[id] then
            error(string.format('The item %d of the option "players" of "networkRollback.newSession" is not the ID of another player. Each item is the ID of one player of the peer, above 0.', slot), 3)
        end
        ids[slot] = id
        slots[id] = slot
    end
    return ids, slots
end

-- The snapshots of the app are functions of the module, which these methods call as those of a `Snapshots` object.
for _, name in ipairs({'save', 'restore', 'discard', 'hashes'}) do
    Session.kAppStates[name] = function(_, step) return snapshots[name](step) end
end

-- Reads the snapshots of the simulation, which are those of the app unless the options give an object of `snapshots.newSnapshots`.
function Session.readSnapshots(states)
    if states == nil then
        return Session.kAppStates
    end
    if type(states) ~= 'userdata' then
        error('The option "snapshots" of "networkRollback.newSession" is an object of "snapshots.newSnapshots", not a ' .. type(states) .. '.', 3)
    end
    return states
end

-- Makes a session for the peer of the match, as `networkRollback.newSession` describes.
function Session.new(options)
    Session.checkKeys(options, Session.kOptions, 'networkRollback.newSession', 3)

    local peer = options.peer
    if type(peer) ~= 'table' and type(peer) ~= 'userdata' then
        error('The option "peer" of "networkRollback.newSession" is the peer of the match, such as one of "net.newPeer", not a ' .. type(peer) .. '.', 2)
    end
    if type(options.step) ~= 'function' then
        error('The option "step" of "networkRollback.newSession" is the function that runs one step of the simulation, not a ' .. type(options.step) .. '.', 2)
    end
    if options.desync ~= nil and not Session.kDesync[options.desync] then
        error('The option "desync" of "networkRollback.newSession" is "report" or "end", not "' .. tostring(options.desync) .. '".', 2)
    end

    local ids, slots = Session.readPlayers(options.players)
    local localSlot = slots[peer.localPlayer]
    if localSlot == nil then
        error(string.format('The player %d of the peer is not one of the players of the session. Make the session once the peer joined, with the IDs of every player.', peer.localPlayer), 2)
    end
    if peer.role == 'server' and localSlot ~= 1 then
        error('The server of the peer is the first player of the session, which keeps the time of the match and relays the packets between its clients.', 2)
    end
    if peer.role == 'client' and localSlot == 1 then
        error('A client is not the first player of the session, which is its server.', 2)
    end

    local self = setmetatable({}, Session)
    self.peer = peer
    self.role = peer.role
    self.peerPlayers = ids
    self.slots = slots
    self.localSlot = localSlot
    self.stepFunction = options.step
    self.minInputDelay = Session.integer(options, 'minInputDelay', 1, 0, Session.kMaxInputDelay)
    self.maxInputDelay = Session.integer(options, 'maxInputDelay', math.max(4, self.minInputDelay), self.minInputDelay, Session.kMaxInputDelay)
    self.maxPrediction = Session.integer(options, 'maxPrediction', 8, 1, Session.kMaxPrediction)
    self.commandSize = Session.integer(options, 'commandSize', 16, 1, Session.kMaxCommandSize)
    self.hashInterval = Session.integer(options, 'hashInterval', 30, 1, 3600)
    self.timeout = Session.number(options, 'timeout', 5, 0, 3600)
    self.returnTime = Session.readReturnTime(options.returnTime)
    self.desyncPolicy = options.desync or 'report'
    self.states = Session.readSnapshots(options.snapshots)
    self.window = math.min(Session.kMaxSteps, 2 * (self.maxPrediction + self.maxInputDelay) + 16)
    self.maxPacket = peer:maxMessageSize('unreliable')
    if Packet.commandsSize(self.commandSize, 1) > self.maxPacket then
        error(string.format('A command of the session takes up to %d bytes, which with its packet is more than the %d bytes that the peer carries in one unreliable message. Lower the option "commandSize".', self.commandSize, self.maxPacket), 2)
    end

    self.clock = net.newMatchClock({stepRate = Session.number(options, 'stepRate', 60, 0, 1000), minInputDelay = self.minInputDelay, maxInputDelay = self.maxInputDelay})
    self.commands = net.newCommandHistory({players = #ids, steps = self.window, commandSize = self.commandSize})

    self.received = {}
    self.acknowledged = {}
    self.heard = {}
    self.delays = {}
    self.pinged = {}
    self.gone = {}

    -- The time at which the match gives up each player that is out of reach, by the slot of the player.
    self.awayUntil = {}
    self.remoteHashes = {}
    for slot = 1, #ids do
        self.received[slot] = 0
        self.acknowledged[slot] = 0
        self.heard[slot] = 0
        self.delays[slot] = self.minInputDelay
        self.remoteHashes[slot] = {}
    end
    self.outgoing = {}
    self.sendBuffer = {}
    self.inputs = {}
    self.localHashes = {}
    self.lastLocal = -1
    self.hashedStep = -1
    self.time = 0
    self.pingTimer = 0
    self.heldTime = 0
    self.reader = Packet.newReader()

    self.signals = {}
    for name in pairs(Session.kEvents) do
        self.signals[name] = signal.newSignal('network-rollback.' .. name)
    end

    self.simulatingGuard = setmetatable({}, {__close = function() snapshots.setSimulating(false) end})
    self.resimulatingGuard = setmetatable({}, {__close = function() snapshots.setResimulating(false) end})

    self.state = 'waiting'
    self.step = 0
    self.players = #ids
    self.slot = localSlot
    self.stalled = false
    self.rollbacks = 0
    self.lastRollback = 0

    self.states:save(0)
    self:addLocal(self.minInputDelay - 1, '')
    self:publish()
    return self
end

-- Moves the session by the seconds of a frame with the command that the local player gives now, as `session:update` describes.
function Session:update(dt, command)
    if self.state == 'ended' then
        error('The rollback session ended. Make a new session for the next match.', 2)
    end
    if type(dt) ~= 'number' or dt ~= dt or dt < 0 then
        error('The seconds of "session:update" are a number of 0 or more.', 2)
    end
    if type(command) ~= 'string' or #command > self.commandSize then
        error(string.format('The command of "session:update" is a string of at most %d bytes, the option "commandSize" of the session.', self.commandSize), 2)
    end

    self.time = self.time + dt
    self:receive()
    self:checkTimeouts()
    if self.state == 'ended' then
        return
    end

    self:ping(dt)
    if self.state == 'waiting' then
        self:tryStart()
    end
    if self:movesClock() then
        self.clock:advance(dt)
    end

    if self.state == 'running' then
        self:rollBack()
        self:runSteps(command, dt)
        self:confirm()
    end
    if self.state ~= 'ended' then
        self:sendCommands()
    end
    self:publish()
end

-- Listens to an event of the session and returns its `Connection`.
function Session:on(event, fn, options)
    local listeners = self.signals[event]
    if listeners == nil then
        error('The rollback session has no event "' .. tostring(event) .. '". Its events are "started", "away", "returned", "stalled", "resumed", "desync", "ended", "message", "joined" and "left".', 2)
    end
    if type(fn) ~= 'function' then
        error('The listener of "session:on" is a function, not a ' .. type(fn) .. '.', 2)
    end
    if options ~= nil then
        Session.checkKeys(options, Session.kListenOptions, 'session:on', 3)
    end
    return listeners:connect(fn, {owner = options and options.owner})
end

-- Returns the list of the IDs of the players that lost the connection or went silent, and that the match waits for.
function Session:awayPlayers()
    local players = {}
    for slot, player in ipairs(self.peerPlayers) do
        if self.awayUntil[slot] then
            players[#players + 1] = player
        end
    end
    return players
end

-- Ends the session without telling the other players, who hear the peer leave once the app closes it. The snapshots forget every step of the session.
function Session:close()
    if self.state ~= 'ended' then
        self.state = 'ended'
        self.states:discard(self.step + 1)
    end
    for _, listeners in pairs(self.signals) do
        listeners:clear()
    end
end

-- Reads what reached the peer since the last update: the packets of the session, and the other messages and the players that joined or left, which the session hands the app through its events.
function Session:receive()
    local events = self.peer:receive()
    for _, event in ipairs(events) do
        local slot = self.slots[event.player]
        if slot and event.kind ~= 'received' then
            self.gone[slot] = event.kind == 'left' or nil
        end
    end

    for _, event in ipairs(events) do
        if event.kind == 'received' then
            if Packet.isPacket(event.data) then
                self:readPacket(event)
            else
                self.signals.message:emit(event)
            end
        elseif event.kind == 'joined' then
            self.signals.joined:emit(event)
            self:playerJoined(event.player, event.returned)
        elseif event.kind == 'left' then
            self.signals.left:emit(event)
            self:playerLeft(event.player, event.mayReturn)
        end
    end
end

-- Ends the session once a player of the match leaves for good, and waits for one that only lost its connection.
function Session:playerLeft(player, mayReturn)
    local slot = self.slots[player]
    if slot == nil or self.state == 'ended' then
        return
    end
    if self.role == 'client' and slot ~= 1 then
        return
    end
    if mayReturn and self.returnTime > 0 then
        self:wait(slot)
        return
    end
    self:tellLeft(slot)
    self:finish('playerLeft', string.format('The player %d left the match.', player), player)
end

-- Hears a player that the peer reaches again. One that comes back goes on with its next packet, and a new player that took its place knows nothing of the match.
function Session:playerJoined(player, returned)
    local slot = self.slots[player]
    if slot and self.awayUntil[slot] and not returned then
        self:playerLeft(player, false)
    end
end

-- Tells the clients of the server that a player left the match for good, since they reach each other only through it.
function Session:tellLeft(slot)
    if self.role ~= 'server' then
        return
    end
    for other = 2, #self.peerPlayers do
        if other ~= slot then
            self:send(other, Packet.left(1, other, slot), Session.kReliable)
        end
    end
end

-- Holds the match for a player that is out of reach, until a packet of it arrives or its time runs out. Every packet repeats the commands that the other side has not acknowledged, so the match then goes on from the same step.
function Session:wait(slot)
    if self.awayUntil[slot] == nil then
        self.awayUntil[slot] = self.time + self.returnTime
        self.signals.away:emit({player = self.peerPlayers[slot], returnTime = self.returnTime})
    end
end

function Session:readPacket(event)
    if self.state == 'ended' then
        return
    end

    local reader = self.reader
    local version, kind, from, to = reader:open(event.data)
    if version ~= Packet.kVersion then
        self:finish('version', string.format('The player %d plays with another version of the Network Rollback plugin. Every player of a match needs the same version.', event.player), event.player)
        return
    end

    local sender = self.slots[event.player]
    local count = #self.peerPlayers
    local relayed = self.role == 'client' and sender == 1
    local valid = sender ~= nil and from >= 1 and from <= count and to >= 1 and to <= count and from ~= to and (from == sender or relayed)
    if not valid then
        self:invalid(event.player)
        return
    end

    if to ~= self.localSlot then
        if self.role ~= 'server' or from ~= sender then
            self:invalid(event.player)
            return
        end
        if not self.gone[to] then
            self.peer:send(self.peerPlayers[to], event.data, {channel = event.channel})
        end
        return
    end

    self:hear(from)
    if kind == Packet.kCommands then
        self:readCommands(from, event.player)
    elseif kind == Packet.kPing and self.localSlot == 1 then
        self:readPing(from, event.player)
    elseif kind == Packet.kPong and from == 1 then
        self:readPong(event.player)
    elseif kind == Packet.kHashes then
        self:readHashes(from, event.player)
    elseif kind == Packet.kLeft and from == 1 then
        self:readLeft(event.player)
    else
        self:invalid(event.player)
    end
end

-- Notes that a packet of a player arrived, which brings back one that the match waits for.
function Session:hear(slot)
    self.heard[slot] = self.time
    if self.awayUntil[slot] then
        self.awayUntil[slot] = nil
        self.signals.returned:emit({player = self.peerPlayers[slot], step = self.step})
    end
end

-- Keeps the commands of a packet that continue the commands of the player without a gap, and what the player acknowledged of the commands of this machine.
function Session:readCommands(from, player)
    local reader = self.reader
    local acknowledged = reader:u32()
    local first = reader:u32()
    local count = reader:u16()
    if reader.failed or acknowledged > self.lastLocal + 1 then
        self:invalid(player)
        return
    end
    if acknowledged > self.acknowledged[from] then
        self.acknowledged[from] = acknowledged
    end

    local limit = self:addLimit()
    for index = 0, count - 1 do
        local command = reader:text(2)
        if reader.failed or #command > self.commandSize then
            self:invalid(player)
            return
        end

        local step = first + index
        if step == self.received[from] and step < limit then
            self.commands:add(from, step, command)
            self.received[from] = step + 1
        end
    end

    if not reader:finished() then
        self:invalid(player)
    end
end

-- Answers the ping of a player with the step of the clock of the match. Before the match starts, a ping tells the first player that the other one is there.
function Session:readPing(from, player)
    local reader = self.reader
    local time = reader:f64()
    local delay = reader:u8()
    if not reader:finished() or time ~= time or time < 0 or time == math.huge or delay > Session.kMaxInputDelay then
        self:invalid(player)
        return
    end

    self.delays[from] = delay
    self.pinged[from] = true
    self:send(from, Packet.pong(1, from, time, self.clock.preciseStep, self.state == 'running'), Session.kUnreliable)
end

function Session:readPong(player)
    local reader = self.reader
    local time = reader:f64()
    local step = reader:f64()
    local running = reader:u8()
    local valid = reader:finished() and time == time and time >= 0 and time <= self.clock.time and step == step and step >= 0 and step ~= math.huge and running <= 1
    if not valid then
        self:invalid(player)
        return
    end
    if running == 1 then
        self.clock:addSample(time, step)
    end
end

-- Keeps the hashes of a step of another player until this machine confirmed the step too, then compares them.
function Session:readHashes(from, player)
    local reader = self.reader
    local step = reader:u32()
    local count = reader:u16()
    local parts = {}
    for index = 1, count do
        local name = reader:text(1)
        parts[index] = {name = name, hash = reader:i64()}
    end
    if not reader:finished() or step % self.hashInterval ~= 0 or step > self.hashedStep + self.window then
        self:invalid(player)
        return
    end

    if step > self.hashedStep then
        self.remoteHashes[from][step] = parts
        return
    end
    local localParts = self.localHashes[step]
    if localParts then
        self:compare(from, step, localParts, parts)
    end
end

function Session:readLeft(player)
    local reader = self.reader
    local slot = reader:u8()
    if not reader:finished() or slot < 2 or slot > #self.peerPlayers then
        self:invalid(player)
        return
    end
    self.gone[slot] = true
    self:finish('playerLeft', string.format('The player %d left the match.', self.peerPlayers[slot]), self.peerPlayers[slot])
end

function Session:invalid(player)
    self:finish('invalidPacket', string.format('The player %d sent a packet of the session that is damaged or breaks the protocol of the plugin.', player), player)
end

function Session:checkTimeouts()
    if self.state == 'ended' then
        return
    end
    for slot = 1, #self.peerPlayers do
        if self.awayUntil[slot] then
            self:checkReturn(slot)
        elseif slot ~= self.localSlot and self.time - self.heard[slot] > self.timeout then
            self:hearSilence(slot)
        end
        if self.state == 'ended' then
            return
        end
    end
end

-- Waits for a player that went silent in a running match. A player that sent nothing since the session was made never came, so nobody waits for its return.
function Session:hearSilence(slot)
    if self.state == 'running' and self.returnTime > 0 then
        self:wait(slot)
        return
    end
    local player = self.peerPlayers[slot]
    self:finish('timeout', string.format('The player %d sent nothing for %g seconds.', player, self.timeout), player)
end

-- Ends the match once the time of a player that is out of reach ran out. The server decides it for its clients, which hear of each other only through it.
function Session:checkReturn(slot)
    if self.time < self.awayUntil[slot] or (self.role == 'client' and slot ~= 1) then
        return
    end
    self:tellLeft(slot)
    local player = self.peerPlayers[slot]
    self:finish('timeout', string.format('The player %d did not come back within %g seconds.', player, self.returnTime), player)
end

-- Tells whether the time of the match goes on. The first player keeps it, so its clock stands still while the match waits, and every player goes on from the step where it stood.
function Session:movesClock()
    if self.localSlot ~= 1 then
        return true
    end
    return self.state == 'running' and not self.stalled
end

-- Pings the first player, which keeps the time of the match, with the input delay of this machine.
function Session:ping(dt)
    if self.localSlot == 1 then
        return
    end
    self.pingTimer = self.pingTimer - dt
    if self.pingTimer > 0 then
        return
    end
    self.pingTimer = Session.kPingInterval
    self:send(1, Packet.ping(self.localSlot, 1, self.clock.time, self.clock.inputDelay), Session.kUnreliable)
end

-- Starts the match: the first player once every other player pinged it, and every other player once its clock follows the first one.
function Session:tryStart()
    if self.localSlot == 1 then
        for slot = 2, #self.peerPlayers do
            if not self.pinged[slot] then
                return
            end
        end
    elseif not self.clock.synced then
        return
    end
    self.state = 'running'
    self.signals.started:emit({step = self.step})
end

-- The steps by which the command of the local player waits: the delay of the clock on a player that follows the first one, and on the first player the longest delay of the others, so every player waits about as long.
function Session:currentDelay()
    if self.localSlot ~= 1 then
        return self.clock.inputDelay
    end
    local delay = self.minInputDelay
    for slot = 2, #self.peerPlayers do
        delay = math.max(delay, self.delays[slot])
    end
    return math.min(delay, self.maxInputDelay)
end

-- The first step that the command history cannot take yet. The history keeps a window of steps that slides forward as commands of later steps arrive, so a command reaches at most a window past the first step that some player has not confirmed or that the session has not run, whose commands the history must still hold.
function Session:addLimit()
    return math.min(self.commands.unconfirmedStep, self.step) + self.window
end

-- Gives the local player the command for every step up to `target` that it has no command for yet, while the history and the commands that wait for an acknowledgement have room.
function Session:addLocal(target, command)
    if target <= self.lastLocal then
        return
    end

    local oldest = self.lastLocal + 1
    for slot = 1, #self.peerPlayers do
        if slot ~= self.localSlot and not self.gone[slot] then
            oldest = math.min(oldest, self.acknowledged[slot])
        end
    end
    if target >= self:addLimit() or target - oldest >= self.window then
        return
    end

    for step = self.lastLocal + 1, target do
        self.commands:add(self.localSlot, step, command)
        self.outgoing[step % self.window + 1] = command
    end
    self.lastLocal = target
end

-- Plays one step of the simulation with the command of every player, confirmed or predicted, and saves the state that the next step starts from.
function Session:run(step)
    local inputs = self.inputs
    for slot = 1, #self.peerPlayers do
        inputs[slot] = self.commands:get(slot, step)
    end

    do
        snapshots.setSimulating(true)
        local guard <close> = self.simulatingGuard
        self.stepFunction(step, inputs)
    end
    self.states:save(step + 1)
end

-- Takes back the snapshot of the earliest step whose prediction a late command contradicted, and plays the steps from there again without the effects that played the first time.
function Session:rollBack()
    local mismatch = self.commands:takeMismatch()
    if mismatch == nil or mismatch >= self.step then
        return
    end

    self.states:restore(mismatch)
    do
        snapshots.setResimulating(true)
        local guard <close> = self.resimulatingGuard
        for again = mismatch, self.step - 1 do
            self:run(again)
        end
    end
    self.rollbacks = self.rollbacks + 1
    self.lastRollback = self.step - mismatch
end

-- Runs the steps that the clock asks for, until the session predicts as far as it may or the local commands have no room, which holds it until the commands of the other players arrive. A hold that lasts longer than a moment stalls the session, which the event `stalled` tells, so a short wait of a step or two never shows.
function Session:runSteps(command, dt)
    local ran = 0
    local blocked = false
    while self.step < self.clock.step and ran < Session.kMaxCatchUp do
        if self.step - self.commands.unconfirmedStep >= self.maxPrediction then
            blocked = true
            break
        end
        self:addLocal(self.step + self:currentDelay(), command)
        if self.lastLocal < self.step then
            blocked = true
            break
        end

        self:run(self.step)
        self.step = self.step + 1
        ran = ran + 1
    end

    if ran > 0 then
        self.heldTime = 0
        if self.stalled then
            self.stalled = false
            self.signals.resumed:emit({step = self.step})
        end
        return
    end
    if not blocked then
        return
    end
    self.heldTime = self.heldTime + dt
    if self.heldTime >= Session.kStallNotice and not self.stalled then
        self.stalled = true
        self.signals.stalled:emit({players = self:waitingPlayers()})
    end
end

-- The players whose commands the session waits for.
function Session:waitingPlayers()
    local players = {}
    for slot = 1, #self.peerPlayers do
        if slot ~= self.localSlot and self.received[slot] <= self.commands.unconfirmedStep then
            players[#players + 1] = self.peerPlayers[slot]
        end
    end
    return players
end

-- Shares the hashes of the steps that became final, whose commands every player confirmed, and forgets the snapshots that no rollback needs anymore.
function Session:confirm()
    local final = math.min(self.commands.unconfirmedStep, self.step)
    if final <= self.hashedStep then
        return
    end

    for step = self.hashedStep + 1, final do
        if step % self.hashInterval == 0 then
            self:shareHashes(step)
            if self.state == 'ended' then
                return
            end
        end
    end
    self.hashedStep = final
    self.states:discard(final)
end

function Session:shareHashes(step)
    local parts = self.states:hashes(step)
    self.localHashes[step] = parts
    self.localHashes[step - Session.kHashesKept * self.hashInterval] = nil

    for slot = 1, #self.peerPlayers do
        if slot ~= self.localSlot then
            self:send(slot, Packet.hashes(self.localSlot, slot, step, parts), Session.kReliable)
            local remoteParts = self.remoteHashes[slot][step]
            if remoteParts then
                self.remoteHashes[slot][step] = nil
                self:compare(slot, step, parts, remoteParts)
            end
        end
    end
end

-- Compares the hashes of the parts of a step with those of another player, and reports the parts that differ.
function Session:compare(slot, step, localParts, remoteParts)
    local remote = {}
    for _, part in ipairs(remoteParts) do
        remote[part.name] = part.hash
    end

    local differing = {}
    local names = {}
    for _, part in ipairs(localParts) do
        names[part.name] = true
        if remote[part.name] ~= part.hash then
            differing[#differing + 1] = {name = part.name, hash = part.hash, remoteHash = remote[part.name]}
        end
    end
    for _, part in ipairs(remoteParts) do
        if not names[part.name] then
            differing[#differing + 1] = {name = part.name, remoteHash = part.hash}
        end
    end
    if #differing == 0 then
        return
    end

    local player = self.peerPlayers[slot]
    self.signals.desync:emit({step = step, player = player, parts = differing})
    if self.desyncPolicy == 'end' then
        local listed = {}
        for index, part in ipairs(differing) do
            listed[index] = '"' .. part.name .. '"'
        end
        self:finish('desync', string.format('The state of the step %d differs from the one of the player %d in the parts %s.', step, player, table.concat(listed, ', ')), player)
    end
end

-- Sends every other player the local commands that it has not acknowledged, as many as one unreliable message carries, with the next step of its commands that this machine holds.
function Session:sendCommands()
    local buffer = self.sendBuffer
    for slot = 1, #self.peerPlayers do
        if slot ~= self.localSlot and not self.gone[slot] then
            local first = self.acknowledged[slot]
            local count = 0
            local total = 0
            for step = first, self.lastLocal do
                local command = self.outgoing[step % self.window + 1]
                if Packet.commandsSize(total + #command, count + 1) > self.maxPacket then
                    break
                end
                count = count + 1
                buffer[count] = command
                total = total + #command
            end
            self:send(slot, Packet.commands(self.localSlot, slot, self.received[slot], first, buffer, count), Session.kUnreliable)
        end
    end
end

-- Sends a packet to the player of a slot, through the server when this machine is a client and the player another client.
function Session:send(slot, data, options)
    local target = slot
    if self.role == 'client' then
        target = 1
    end
    if self.gone[slot] or self.gone[target] then
        return
    end
    self.peer:send(self.peerPlayers[target], data, options)
end

function Session:finish(reason, message, player)
    self.state = 'ended'
    self.states:discard(self.step + 1)
    self.signals.ended:emit({reason = reason, message = message, player = player})
end

-- Refreshes the properties that the app reads.
function Session:publish()
    self.confirmedStep = self.commands.unconfirmedStep
    self.inputDelay = self:currentDelay()
    self.roundTrip = self.clock.roundTrip
    if self.state == 'running' and self.step == self.clock.step then
        self.alpha = self.clock.alpha
    else
        self.alpha = 0
    end
end

return Session
