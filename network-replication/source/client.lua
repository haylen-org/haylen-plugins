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
    options = 'The player %d runs the match with another "stepRate", "sendInterval" or "maxObjects". Every player of a match needs the same ones.',
    calls = 'The player %d describes other calls in the option "calls". Every player of a match needs the same ones in the same order.',
    authority = 'The player %d is not the authority of its session. Name the player that decides the state in the option "authority".',
}

function Client.new(session)
    -- The description of the types is checked and hashed before the player has an ID, which a client takes as it joins.
    local described = {authority = true}
    for key, value in pairs(session.stateOptions) do
        described[key] = value
    end

    local self = setmetatable({session = session, pending = {}, helloTimer = 0, pingTimer = 0, resyncs = 0, unsent = 0}, Client)
    self.hash = net.newStateReplicator(described).hash
    self.number = math.random(1, Client.kMaxNumber)
    self.asked = session.data == nil and '' or net.encodeMessagePack(session.data)
    self.heard = 0
    for player in pairs(session.reached) do
        self:joined(player)
    end
    return self
end

function Client:joined(player)
    local session = self.session
    if session.authority == nil then
        session.authority = player
    end
    if player == session.authority then
        self.heard = session.time
        self.helloTimer = 0
    end
end

function Client:left(player)
    if player == self.session.authority then
        self:finish('left', string.format('The player %d, which decides the state of the match, left it or disconnected this player.', player))
    end
end

function Client:getPlayers()
    return self.playerNumber and {self.session.authority} or {}
end

function Client:finish(reason, message)
    local session = self.session
    session.state = 'ended'
    session.outgoing = {}
    session.signals.ended:emit({reason = reason, message = message})
end

function Client:update(dt)
    local session = self.session
    local authority = session.authority
    local steps = session.clock:advance(dt)
    if authority == nil or not session.reached[authority] then
        return
    end
    if session.time - self.heard > session.timeout then
        self:finish('timeout', string.format('The player %d, which decides the state of the match, sent nothing for %g seconds.', authority, session.timeout))
        return
    end

    if self.playerNumber == nil then
        self:ask(dt)
        return
    end
    self:ping(dt)
    if session.state == 'waiting' and session.clock.synced then
        self:start()
    end
    if session.state ~= 'running' then
        return
    end

    self:runSteps(steps)
    if session.state == 'running' then
        self:show(dt)
    end
    if session.state == 'running' then
        self:sendCalls()
    end
end

-- Asks the authority to join, again from time to time until it answers, since its session may not exist yet.
function Client:ask(dt)
    self.helloTimer = self.helloTimer - dt
    if self.helloTimer > 0 then
        return
    end
    self.helloTimer = Client.kHelloInterval
    self.session:send(self.session.authority, Packet.hello(self.number, self.session:agreed(self.hash), self.asked), Packet.kReliable)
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
    if self.unsent >= session.sendInterval and self.writes then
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
    if clock.resyncs ~= self.resyncs then
        self.resyncs = clock.resyncs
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
            session:hear(item.call, session.authority, item.object, item.arguments, item.step)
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
        if version == Packet.kVersion and kind == Packet.kHello then
            session:send(player, Packet.refuse(number, 'authority', ''), Packet.kReliable)
        end
        return
    end
    if version ~= Packet.kVersion then
        self:finish('version', string.format(Client.kRefusals.version, player))
        return
    end

    local valid = true
    if self.playerNumber == nil then
        if number == self.number and kind == Packet.kWelcome then
            valid = self:readWelcome(reader)
        elseif number == self.number and kind == Packet.kRefuse then
            valid = self:readRefuse(player, reader)
        end
    elseif number == self.playerNumber then
        self.heard = session.time
        valid = self:readMatch(player, kind, reader)
    end
    if not valid then
        self:finish('invalidPacket', string.format('The player %d sent a packet of the session that is damaged or breaks the protocol of the plugin.', player))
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
    return false
end

function Client:readWelcome(reader)
    local session = self.session
    local playerNumber = reader:u16()
    local decoded, data = session:decode(reader:rest())
    if reader.failed or not decoded or playerNumber == 0 then
        return false
    end

    local options = {localPlayer = session.peer.localPlayer}
    for key, value in pairs(session.stateOptions) do
        options[key] = value
    end
    session.replicator = net.newStateReplicator(options)
    session.replicator:addPlayer(session.authority)
    self.playerNumber = playerNumber
    self.welcome = data
    self.heard = session.time
    return true
end

function Client:readRefuse(player, reader)
    local reason = reader:text('<B', 1)
    local message = reader:text('<I2', 2)
    local sentence = Client.kRefusals[reason]
    if not reader:finished() or (sentence == nil and reason ~= 'refused') then
        return false
    end
    self:finish(reason, sentence and string.format(sentence, player) or message)
    return true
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
    self.pending[#self.pending + 1] = {call = call, object = object ~= 0 and object or nil, step = step, arguments = arguments}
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
