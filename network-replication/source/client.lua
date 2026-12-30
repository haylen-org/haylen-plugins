-- The side of a player that shows the state of a match which another player decides. It asks the authority to join, follows its clock through pings, shows the state a few steps late so the next one already arrived, and writes the fields of the objects that it owns.
local net = require('haylen.net')
local Packet = require('network-replication.packet')

local Client = {}
Client.__index = Client

Client.kHelloInterval = 1
Client.kPingInterval = 0.25

-- The steps that a player shows the state behind what the network needs: an object that stops says so three steps later.
Client.kMargin = 3

-- The share of real time by which the delay of the view grows or shrinks, so nobody sees the time run at another speed.
Client.kDelayChange = 0.1

-- The seconds that a reliable call waits for an object that has not arrived.
Client.kObjectWait = 1
Client.kMaxNumber = 65535

-- Why the authority refuses a player, in the words that the player reads. The sentence of a refusal of the app comes with it.
Client.kRefusals = {
    version = 'The player %d plays with another version of the Network Replication plugin. Every player of a match needs the same version.',
    types = 'The player %d describes other types of objects in the option "types". Every player of a match needs the same version of the app.',
    options = 'The player %d runs the match with another "stepRate", "sendInterval", "maxObjects" or "migration". Every player of a match needs the same ones.',
    calls = 'The player %d describes other calls in the option "calls". Every player of a match needs the same ones in the same order.',
    authority = 'The player %d is not the authority of its session. Name the player that decides the state in the option "authority".',
}

function Client.new(session)
    -- The description of the types is checked and hashed before the player has an ID, which a client takes as it joins.
    local described = {authority = true}
    for key, value in pairs(session.stateOptions) do
        described[key] = value
    end

    local self = setmetatable({session = session, pending = {}, helloTimer = 0, pingTimer = 0, resyncCount = 0, unsent = 0, waits = false}, Client)

    -- The players that go on as the authority in this order once the one of the match leaves, and the authorities that this player lost.
    self.players = {}
    self.lost = {}
    self.hash = net.newStateReplicator(described).hash
    self.number = math.random(1, Client.kMaxNumber)
    self.asked = session.data == nil and '' or net.encodeMessagePack(session.data)
    self.heard = 0

    -- The time at which this player gives up an authority that is out of reach and may come back.
    self.awayUntil = nil
    for player in pairs(session.reached) do
        self:joined(player)
    end
    return self
end

function Client:joined(player, returned)
    local session = self.session
    if self.awayUntil and player == session.authority and not returned then
        self:loseAuthority('left', self:describeLeave(player))
        return
    end
    if session.authority == nil then
        session.authority = player
    end
    if player == session.authority then
        self.heard = session.time
        self.helloTimer = 0
    end
end

function Client:left(player, mayReturn)
    if player ~= self.session.authority or self.waits then
        return
    end
    if mayReturn and self:canWait() then
        self:wait()
    else
        self:loseAuthority('left', self:describeLeave(player))
    end
end

function Client:describeLeave(player)
    return string.format('The player %d, which decides the state of the match, left it or disconnected this player.', player)
end

-- Tells whether this player waits for an authority that is out of reach. A match that goes on with another authority does not wait while this player reaches one of the others.
function Client:canWait()
    local session = self.session
    if session.returnTime <= 0 or session.isMigrating then
        return false
    end
    for _, player in ipairs(session.migration and self.players or {}) do
        if player ~= session.authority and player ~= session.peer.localPlayer and session.reached[player] then
            return false
        end
    end
    return true
end

-- Keeps the match as it is until the authority is heard again or its time runs out.
function Client:wait()
    if self.awayUntil == nil then
        self.awayUntil = self.session.time + self.session.returnTime
        self.session:tellAway(self.session.authority)
    end
end

function Client:getAwayPlayers()
    return self.awayUntil and {self.session.authority} or {}
end

-- Goes on with the next authority after the one of the match left, or ends the match.
function Client:loseAuthority(reason, message)
    local session = self.session
    self.lost[session.authority] = true
    self.awayUntil = nil
    if not session.migration or session.state ~= 'running' then
        session:finish(reason, message)
        return
    end
    self.loss = {reason = reason, message = message, time = session.time}
    self.waits = true
    self.playerNumber = nil
    session.isMigrating = true
    self:goOn()
end

-- Follows the next authority. The app may learn a moment later who it is, so its function is asked in every update for as long as a silent player stays, while the players that go on in their order know it at once.
function Client:goOn()
    local session = self.session
    local player = self:nextAuthority()
    if player then
        self.waits = false
        self:follow(player, self.loss.reason, self.loss.message)
    elseif type(session.migration) ~= 'function' or session.time - self.loss.time > session.timeout then
        session:finish(self.loss.reason, self.loss.message)
    end
end

-- The player that the function of the app names, or the first one in the order of the match, which every player holds alike. Nobody goes on with a player that it lost or does not reach.
function Client:nextAuthority()
    local session = self.session
    local players = self.players
    if type(session.migration) == 'function' then
        local player = session.migration()
        if player ~= nil and math.type(player) ~= 'integer' then
            error('The function "migration" of "networkReplication.newSession" returns the ID of a player or "nil", not "' .. tostring(player) .. '".', 0)
        end
        players = {player}
    end
    for _, player in ipairs(players) do
        if not self.lost[player] and (player == session.peer.localPlayer or session.reached[player]) then
            return player
        end
    end
    return nil
end

-- Changes the authority of the state, whose objects stay as they are. This player either decides it from now on or asks the player that does to go on with it.
function Client:follow(player, reason, message)
    local session = self.session
    local earlier = session.authority
    local events = session.replicator:changeAuthority(player)
    local decides = player == session.peer.localPlayer
    if decides then
        session:takeOver(earlier, self.players, reason, message)
    else
        session.authority = player
        self.earlier = earlier
        self.number = self.number % Client.kMaxNumber + 1
        self.heard = session.time
        self.helloTimer = 0
    end
    for _, event in ipairs(events) do
        if session.state == 'running' then
            session.signals[event.kind]:emit(event)
        end
    end
    if decides then
        self:hearPending()
        session:tellTakeOver(earlier, reason, message)
    end
end

-- Hands the app the calls of the earlier authority that wait for their step, since the view of the next one goes on without it.
function Client:hearPending()
    local session = self.session
    for _, item in ipairs(self.pending) do
        if session.state == 'running' and (item.object == nil or session.replicator:hasObject(item.object)) then
            session:hear(item.call, item.player, item.object, item.arguments, item.step)
        end
    end
    self.pending = {}
end

function Client:getPlayers()
    return self.playerNumber and {self.session.authority} or {}
end

function Client:update(dt)
    local session = self.session
    if self.waits then
        self:goOn()
    elseif self.awayUntil then
        if session.time >= self.awayUntil then
            self:loseAuthority('timeout', session:describeLoss(session.authority))
        end
    elseif self:reachesAuthority() and session.time - self.heard > session.timeout then
        self:hearSilence()
    end
    if session.state == 'ended' then
        return
    end
    if session.side ~= self then
        session.side:update(dt)
        return
    end

    local steps = session.clock:advance(dt)
    if not self.waits and not self:reachesAuthority() then
        return
    end
    if self.playerNumber == nil then
        if not self.waits then
            self:ask(dt)
        end
    else
        self:ping(dt)
        if session.state == 'waiting' and session.clock.synced then
            self:start()
        end
    end
    if session.state ~= 'running' then
        return
    end

    self:runSteps(steps)
    if session.state == 'running' then
        self:show(dt)
    end
    if session.state == 'running' and self.playerNumber then
        self:sendCalls()
    end
end

function Client:reachesAuthority()
    local session = self.session
    return session.authority ~= nil and session.reached[session.authority] ~= nil
end

-- Goes on without an authority that stays silent. One that this player just asked to go on with ends the match, since it still follows the earlier authority, which only this player lost.
function Client:hearSilence()
    local session = self.session
    if session.isMigrating then
        session:finish(self.loss.reason, self.loss.message)
        return
    end
    if session.state == 'running' and self:canWait() then
        self:wait()
        return
    end
    self:loseAuthority('timeout', string.format('The player %d, which decides the state of the match, sent nothing for %g seconds.', session.authority, session.timeout))
end

-- Asks the authority to join, again from time to time until it answers, since its session may not exist yet.
function Client:ask(dt)
    self.helloTimer = self.helloTimer - dt
    if self.helloTimer > 0 then
        return
    end
    self.helloTimer = Client.kHelloInterval
    local shown = self.session.isMigrating and self.session.replicator:objects() or {}
    self.session:send(self.session.authority, Packet.hello(self.number, self.session:agreed(self.hash), shown, self.asked), Packet.kReliable)
end

function Client:ping(dt)
    self.pingTimer = self.pingTimer - dt
    if self.pingTimer > 0 then
        return
    end
    self.pingTimer = Client.kPingInterval
    self.session:send(self.session.authority, Packet.ping(self.playerNumber, self.session.clock.time), Packet.kUnreliable)
end

function Client:start()
    local session = self.session
    session.state = 'running'
    session.step = session.clock.step
    session.roundTrip = session.clock.roundTrip
    self.captured = session.step
    session.signals.started:emit({step = session.step, data = self.welcome})
end

-- Runs the steps of this player, which write the fields of its objects, and sends them with what the packets of the authority need to hear confirmed. A clock that moved back at once runs its steps again only from the one after the last captured step.
function Client:runSteps(steps)
    local session = self.session
    local last = session.clock.step
    for step = math.max(last - steps, self.captured) + 1, last do
        if session.stepFunction then
            session.stepFunction(step)
            if session.state == 'ended' then
                return
            end
        end
        session.replicator:capture(step)
        self.captured = step
        self.writes = true
    end

    session.step = last
    self.unsent = self.unsent + steps
    if self.unsent >= session.sendInterval and self.writes and self.playerNumber then
        self.unsent = 0
        session:sendState(session.authority, self.playerNumber)
    end
end

-- Shows the state of a time that lies as far behind the clock as the network needs: half the round trip, twice the jitter, the steps between two packets and a margin.
function Client:show(dt)
    local session = self.session
    local clock = session.clock
    local needed = (clock.roundTrip / 2 + 2 * clock.jitter) * clock.stepRate + session.sendInterval + Client.kMargin
    needed = math.max(session.minViewDelay, math.min(session.maxViewDelay, needed))
    if clock.resyncCount ~= self.resyncCount then
        self.resyncCount = clock.resyncCount
        session.viewDelay = needed
        session.viewStep = math.max(0, clock.preciseStep - needed)
    else
        local change = Client.kDelayChange * dt * clock.stepRate
        session.viewDelay = session.viewDelay + math.max(-change, math.min(change, needed - session.viewDelay))
        session.viewStep = math.max(session.viewStep, clock.preciseStep - session.viewDelay)
    end
    session.roundTrip = clock.roundTrip

    -- A call shows with the state of its step, so it comes after the objects that appeared and before the ones that left.
    local events = session.replicator:update(session.viewStep)
    local removed = {}
    for _, event in ipairs(events) do
        if event.kind == 'removed' then
            removed[event.object] = true
        elseif session.state == 'running' then
            session.signals[event.kind]:emit(event)
        end
    end
    self:deliver(removed)
    for _, event in ipairs(events) do
        if event.kind == 'removed' and session.state == 'running' then
            session.signals.removed:emit(event)
        end
    end
end

-- Hands the app the calls whose step shows now. A reliable call waits a moment for an object that has not arrived, and every other call goes on without it.
function Client:deliver(removed)
    local session = self.session
    local pending = self.pending
    if #pending == 0 then
        return
    end

    self.pending = {}
    for _, item in ipairs(pending) do
        local shown = item.object == nil or removed[item.object] or session.replicator:hasObject(item.object)
        if session.state ~= 'running' then
            return
        elseif item.step > session.viewStep then
            self.pending[#self.pending + 1] = item
        elseif shown then
            session:hear(item.call, item.player, item.object, item.arguments, item.step)
        elseif item.call.reliable then
            item.due = item.due or session.time
            if session.time - item.due < Client.kObjectWait then
                self.pending[#self.pending + 1] = item
            end
        end
    end
end

function Client:readPacket(player, data)
    local session = self.session
    local reader = session.reader
    local version, kind, number = reader:open(data)
    if player ~= session.authority then
        if version == Packet.kVersion and kind == Packet.kHello and not session.isMigrating then
            local known = session.migration and session.authority or ''
            session:send(player, Packet.refuse(number, 'authority', tostring(known)), Packet.kReliable)
        end
        return
    end
    if version ~= Packet.kVersion then
        self.session:finish('version', string.format(Client.kRefusals.version, player))
        return
    end

    local valid = true
    local heard = false
    if self.playerNumber == nil then
        if number == self.number and kind == Packet.kWelcome then
            valid = self:readWelcome(reader)
            heard = true
        elseif number == self.number and kind == Packet.kRefuse then
            valid = self:readRefuse(player, reader)
        end
    elseif number == self.playerNumber then
        self.heard = session.time
        valid = self:readMatch(player, kind, reader)
        heard = true
    end
    if not valid then
        self.session:finish('invalidPacket', string.format('The player %d sent a packet of the session that is damaged or breaks the protocol of the plugin.', player))
    elseif heard and self.awayUntil then
        self.awayUntil = nil
        session.signals.returned:emit({player = player})
    end
end

-- Reads a packet of the match that took this player in.
function Client:readMatch(player, kind, reader)
    if kind == Packet.kPong then
        return self:readPong(reader)
    end
    if kind == Packet.kState then
        return self.session:readState(player, reader:rest())
    end
    if kind == Packet.kCall then
        return self:readCall(reader)
    end
    if kind == Packet.kPlayers and self.session.migration then
        self.players = reader:readIds(reader:rest(), Client.kMaxNumber)
        return reader:finished()
    end
    return false
end

function Client:readWelcome(reader)
    local session = self.session
    local playerNumber = reader:u16()
    local decoded, data = session:decode(reader:rest())
    if reader.failed or not decoded or playerNumber == 0 then
        return false
    end

    self.playerNumber = playerNumber
    self.heard = session.time
    if session.isMigrating then
        session.isMigrating = false
        session.signals.migrated:emit({authority = session.authority, earlier = self.earlier, data = data})
        return true
    end

    session:fitPackets()
    local options = {localPlayer = session.peer.localPlayer}
    for key, value in pairs(session.stateOptions) do
        options[key] = value
    end
    session.replicator = net.newStateReplicator(options)
    session.replicator:addPlayer(session.authority)
    self.welcome = data
    return true
end

function Client:readRefuse(player, reader)
    local reason = reader:text('<B', 1)
    local message = reader:text('<I2', 2)
    local sentence = Client.kRefusals[reason]
    if not reader:finished() or (sentence == nil and reason ~= 'refused') then
        return false
    end
    if reason == 'authority' and self:isRedirected(message) then
        return true
    end
    self.session:finish(reason, sentence and string.format(sentence, player) or message)
    return true
end

-- Tells whether a player that is not the authority sent this one on to the one that is, which it then asks. A player whose authority left goes on asking the same one, which has not heard of the loss yet when it names the earlier authority.
function Client:isRedirected(message)
    local session = self.session
    local authority = math.tointeger(tonumber(message))
    if not session.migration then
        return false
    end
    if authority and authority ~= session.peer.localPlayer and not self.lost[authority] and session.reached[authority] then
        session.authority = authority
        self.helloTimer = 0
        if session.isMigrating then
            session.replicator:changeAuthority(authority)
        end
        return true
    end
    return session.isMigrating
end

function Client:readPong(reader)
    local clock = self.session.clock
    local time = reader:time()
    local step = reader:time()
    if not reader:finished() or time > clock.time then
        return false
    end
    clock:addSample(time, step)
    return true
end

function Client:readCall(reader)
    local session = self.session
    local step = reader:time()
    local call = session.calls[reader:u8()]
    local object = reader:u32()
    local decoded, arguments = session:decode(reader:rest())
    if reader.failed or call == nil or call.caller ~= 'authority' or not decoded then
        return false
    end
    self.pending[#self.pending + 1] = {call = call, player = session.authority, object = object ~= 0 and object or nil, step = step, arguments = arguments}
    return true
end

-- Makes a call of the app of this player, which the authority hears. Returns the sentence that says what is wrong with the call, or nothing.
function Client:call(call, object, player, arguments)
    local session = self.session
    if call.caller == 'authority' then
        return string.format('The call "%s" belongs to the authority of the match, so this player only hears it.', call.name)
    end
    if player ~= nil then
        return string.format('Only a call of the authority takes the option "player", and "%s" is not one.', call.name)
    end
    if call.caller == 'owner' and session.replicator:owner(object) ~= session.peer.localPlayer then
        return string.format('The call "%s" belongs to the owner of the object %d, which this player is not.', call.name, object)
    end
    -- A call that a lost connection cannot carry reaches nobody, since its moment is over once the player is back.
    if not self:reachesAuthority() then
        return nil
    end
    session.outgoing[#session.outgoing + 1] = {call = call, body = Packet.callBody(session.viewStep, call.index, object or 0, arguments)}
    return nil
end

function Client:sendCalls()
    local session = self.session
    if #session.outgoing == 0 then
        return
    end
    for _, item in ipairs(session.outgoing) do
        session:send(session.authority, Packet.header(Packet.kCall, self.playerNumber) .. item.body, item.call.channel)
    end
    session.outgoing = {}
end

return Client
