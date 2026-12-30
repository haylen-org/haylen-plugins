-- The side of the player that decides the state of a match, such as a dedicated server or the player who hosts it. It takes the players that ask to join, runs the steps of the simulation, captures each one and sends every player what changed for it, and it checks each call of a player before the app hears it.
local net = require('haylen.net')
local Options = require('network-replication.options')
local Packet = require('network-replication.packet')

local Authority = {}
Authority.__index = Authority

Authority.kAcceptance = {groups = true, bytesPerStep = true, data = true}
Authority.kMaxNumber = 65535

function Authority.new(session)
    local options = {authority = true, localPlayer = session.peer.localPlayer}
    for key, value in pairs(session.stateOptions) do
        options[key] = value
    end
    session.replicator = net.newStateReplicator(options)
    return Authority.make(session)
end

-- Makes the side of a player that goes on after the authority `earlier` left the match, whose replicator already decides the state. The players of the match ask this one to go on, and it waits for them for the time after which a silent player leaves. The reason and the sentence of the loss end the match when it turns out that only this player lost the authority, since the others then never ask.
function Authority.takeOver(session, earlier, players, reason, message)
    local self = Authority.make(session)
    local localPlayer = session.peer.localPlayer
    for _, player in ipairs(players) do
        self.returning[player] = player ~= localPlayer and player ~= earlier or nil
    end
    -- The owner of an object may have joined so late that this player never heard of it.
    for _, object in ipairs(self.state:objects()) do
        local owner = self.state:owner(object)
        if owner ~= nil and owner ~= localPlayer then
            self.returning[owner] = true
        end
    end
    self.returnTime = session.time + session.timeout
    self.loss = {reason = reason, message = message}
    return self
end

function Authority.make(session)
    -- The players of the match by their IDs with the number, the time of the last packet and, for one that the match waits for, the time at which it gives the player up, and their IDs in the order they joined.
    local self = setmetatable({session = session, state = session.replicator, players = {}, order = {}}, Authority)

    -- The numbers of the packets that asked to join and were answered, and the players whose connection ends with this update.
    self.answered = {}
    self.dropping = {}

    -- The players that left the match while their connection was lost, whose place the peer still holds.
    self.released = {}

    -- The players of an earlier authority that have not asked this one yet.
    self.returning = {}
    self.nextNumber = math.random(1, Authority.kMaxNumber)
    return self
end

function Authority:update(dt)
    local session = self.session
    if session.state == 'waiting' then
        session.state = 'running'
        session.signals.started:emit({step = 0})
    end
    self:checkTimeouts()
    self:checkReturns()
    if session.state ~= 'ended' then
        self:runSteps(dt)
    end
    self:endConnections()
end

-- Runs the steps that the clock asks for. Each one first shows what the owners of objects wrote, then runs the simulation and then captures the state, which the players receive every few steps.
function Authority:runSteps(dt)
    local session = self.session
    local steps = session.clock:advance(dt)
    local last = session.clock.step
    -- A player that became the authority ran some steps already, which the clock may ask for again after it moved back.
    for step = math.max(last - steps, session.step) + 1, last do
        for _, event in ipairs(self.state:update(step)) do
            session.signals[event.kind]:emit(event)
        end
        if session.stepFunction and session.state ~= 'ended' then
            session.stepFunction(step)
        end
        if session.state == 'ended' then
            return
        end

        self.state:capture(step)
        session.step = step
        session.viewStep = step
        if step % session.sendInterval == 0 then
            for _, player in ipairs(self.order) do
                if session.reached[player] then
                    session:sendState(player, self.players[player].number)
                end
            end
            self:sendCalls()
        end
    end
end

-- Hears that the peer reaches a player. A new one asks to join with a packet of its session, and one that comes back goes on with its next packet, unless the match let it go meanwhile.
function Authority:joined(player, returned)
    local released = self.released[player]
    self.released[player] = nil
    if returned and released then
        self.dropping[player] = true
    elseif not returned and self:isAway(player) then
        self:remove(player, 'left', string.format('The player %d left the match.', player))
    end
end

-- Hears that the peer no longer reaches a player, which keeps its place for as long as it may come back. An answer to a packet that asked to join may be lost with the connection, so the player asks again.
function Authority:left(player, mayReturn)
    self.answered[player] = nil
    self.dropping[player] = nil
    if mayReturn and self.players[player] and self.session.returnTime > 0 then
        self:wait(player)
        return
    end
    self.released[player] = mayReturn and self.players[player] ~= nil or nil
    self:remove(player, 'left', string.format('The player %d left the match.', player))
end

-- Keeps the place and the objects of a player that is out of reach, until it is heard again or its time runs out.
function Authority:wait(player)
    local entry = self.players[player]
    if entry.awayUntil then
        return
    end
    entry.awayUntil = self.session.time + self.session.returnTime
    self:tellPlayers()
    self.session:tellAway(player)
end

function Authority:isAway(player)
    local entry = self.players[player]
    return entry ~= nil and entry.awayUntil ~= nil
end

function Authority:getAwayPlayers()
    local players = {}
    for _, player in ipairs(self.order) do
        if self:isAway(player) then
            players[#players + 1] = player
        end
    end
    return players
end

function Authority:hasPlayer(player)
    return self.players[player] ~= nil
end

function Authority:getPlayers()
    return table.move(self.order, 1, #self.order, 1, {})
end

-- Takes a player out of the match, whose objects stay without an owner.
function Authority:remove(player, reason, message)
    if self.returning[player] then
        self:giveUp(player, reason, message)
        return
    end
    if self.players[player] == nil then
        return
    end
    self.players[player] = nil
    for index, other in ipairs(self.order) do
        if other == player then
            table.remove(self.order, index)
            break
        end
    end
    self.state:removePlayer(player)
    self:tellPlayers()
    self.session.signals.left:emit({player = player, reason = reason, message = message})
end

-- Lets a player of an earlier authority go that does not come back, whose objects stay without an owner.
function Authority:giveUp(player, reason, message)
    self.returning[player] = nil
    for _, object in ipairs(self.state:objects()) do
        if self.state:owner(object) == player then
            self.state:setOwner(object, nil)
        end
    end
    self.session.signals.left:emit({player = player, reason = reason, message = message})
end

-- Lets the players go that did not come back in time. When nobody came back although others still reach this player, the match goes on elsewhere, so it ends here.
function Authority:checkReturns()
    local session = self.session
    if next(self.returning) == nil or session.time < self.returnTime then
        return
    end
    if self.loss and #self.order == 0 and self:reachesReturning() then
        session:finish(self.loss.reason, self.loss.message)
        return
    end
    for _, player in ipairs(self:getReturning()) do
        self:giveUp(player, 'timeout', string.format('The player %d did not go on with the match within %g seconds.', player, session.timeout))
    end
end

function Authority:reachesReturning()
    for player in pairs(self.returning) do
        if self.session.reached[player] then
            return true
        end
    end
    return false
end

function Authority:getReturning()
    local players = {}
    for player in pairs(self.returning) do
        players[#players + 1] = player
    end
    table.sort(players)
    return players
end

-- Tells every player who goes on as the authority once this one leaves, which is nobody that the match waits for.
function Authority:tellPlayers()
    local session = self.session
    if not session.migration then
        return
    end
    local present = {}
    for _, player in ipairs(self.order) do
        if not self:isAway(player) then
            present[#present + 1] = player
        end
    end
    for _, player in ipairs(present) do
        session:send(player, Packet.players(self.players[player].number, present), Packet.kReliable)
    end
end

-- Takes a player out of the match and ends its connection, now or once it comes back.
function Authority:drop(player, reason)
    self.dropping[player] = true
    self.released[player] = self:isAway(player) and not self.session.reached[player] or nil
    local messages = {
        timeout = self:isAway(player) and self.session:describeLoss(player) or string.format('The player %d sent nothing for %g seconds.', player, self.session.timeout),
        invalidPacket = string.format('The player %d sent a packet of the session that is damaged or breaks the protocol of the plugin.', player),
        disconnected = string.format('The authority disconnected the player %d.', player),
    }
    if self.players[player] or self.returning[player] then
        self:remove(player, reason, messages[reason])
    else
        self.session.signals.refused:emit({player = player, reason = reason, message = messages[reason]})
    end
end

function Authority:endConnections()
    for player in pairs(self.dropping) do
        if self.session.reached[player] then
            self.session.reached[player] = nil
            self.session.peer:disconnect(player)
        end
    end
    self.dropping = {}
end

function Authority:checkTimeouts()
    for _, player in ipairs(self:getPlayers()) do
        local entry = self.players[player]
        if entry and entry.awayUntil then
            if self.session.time >= entry.awayUntil then
                self:drop(player, 'timeout')
            end
        elseif entry and self.session.time - entry.heard > self.session.timeout then
            self:hearSilence(player)
        end
    end
end

function Authority:hearSilence(player)
    if self.session.returnTime > 0 then
        self:wait(player)
    else
        self:drop(player, 'timeout')
    end
end

function Authority:readPacket(player, data)
    if self.dropping[player] then
        return
    end

    local reader = self.session.reader
    local version, kind, number = reader:open(data)
    if version ~= Packet.kVersion then
        self:refuse(player, 'version', 'version', string.format('The player %d plays with another version of the Network Replication plugin.', player))
        return
    end
    if kind == Packet.kHello then
        self:readHello(player, number, reader)
        return
    end

    -- A packet with another number is a late one of an earlier session on the same peer.
    local entry = self.players[player]
    if entry == nil or entry.number ~= number then
        return
    end
    entry.heard = self.session.time

    local valid = false
    if kind == Packet.kPing then
        valid = self:readPing(player, entry, reader)
    elseif kind == Packet.kState then
        valid = self.session:readState(player, reader:rest())
    elseif kind == Packet.kCall then
        valid = self:readCall(player, reader)
    end
    if not valid then
        self:drop(player, 'invalidPacket')
    elseif entry.awayUntil and self.players[player] == entry then
        entry.awayUntil = nil
        self:tellPlayers()
        self.session.signals.returned:emit({player = player})
    end
end

-- Answers a player that asks to join. The player repeats its packet until the answer arrives, so a packet that was answered before changes nothing, while one of a new session of the player ends its old one.
function Authority:readHello(player, number, reader)
    if self.answered[player] == number then
        return
    end

    local hash = reader:u32()
    local stepRate = reader:time()
    local sendInterval = reader:u8()
    local maxObjects = reader:u32()
    local migration = reader:u8()
    local calls = reader:text('<I4', 4)
    local objects = reader:readIds(reader:text('<I4', 4), self.session.stateOptions.maxObjects * 2)
    local decoded, asked = self.session:decode(reader:rest())
    if not reader:finished() or not decoded then
        self:drop(player, 'invalidPacket')
        return
    end

    local agreed = self.session:agreed(self.state.hash)
    if hash ~= agreed.hash then
        self:refuse(player, number, 'types', string.format('The player %d describes other types of objects.', player))
    elseif stepRate ~= agreed.stepRate or sendInterval ~= agreed.sendInterval or maxObjects ~= agreed.maxObjects or migration ~= agreed.migration then
        self:refuse(player, number, 'options', string.format('The player %d has another "stepRate", "sendInterval", "maxObjects" or "migration".', player))
    elseif calls ~= agreed.calls then
        self:refuse(player, number, 'calls', string.format('The player %d describes other calls.', player))
    else
        self:accept(player, number, objects, asked)
    end
end

-- Refuses a player once for each packet that asks to join, and tells it why.
function Authority:refuse(player, number, reason, message)
    if self.answered[player] == number then
        return
    end
    self.answered[player] = number
    self:remove(player, 'left', string.format('The player %d left the match.', player))
    self.session:send(player, Packet.refuse(math.type(number) == 'integer' and number or 0, reason, reason == 'refused' and message or ''), Packet.kReliable)
    self.session.signals.refused:emit({player = player, reason = reason, message = message})
end

-- Asks the app whether it takes the player, and takes it into the match with its groups and its bytes. A player of an earlier authority goes on in the match, so nobody hears that it joins.
function Authority:accept(player, number, objects, asked)
    local session = self.session
    if self.players[player] then
        self:remove(player, 'left', string.format('The player %d left the match.', player))
    end
    local answer, message
    if session.acceptFunction then
        answer, message = session.acceptFunction(player, asked)
        if session.state == 'ended' then
            return
        end
    end
    if answer == false then
        self:refuse(player, number, 'refused', type(message) == 'string' and message or 'The authority refused the player.')
        return
    end
    if answer == nil or answer == true then
        answer = {}
    end
    if type(answer) ~= 'table' then
        error('The function "accept" of a replication session returns a table, nothing, or false with the reason, not a ' .. type(answer) .. '.', 0)
    end
    Options.checkKeys(answer, Authority.kAcceptance, 'accept', 0)

    self.state:addPlayer(player, {groups = answer.groups or 0, bytesPerStep = answer.bytesPerStep or session.bytesPerStep, objects = objects})
    self.answered[player] = number
    self.players[player] = {number = self.nextNumber, heard = session.time}
    self.order[#self.order + 1] = player
    session:send(player, Packet.welcome(number, self.nextNumber, answer.data == nil and '' or net.encodeMessagePack(answer.data)), Packet.kReliable)
    self.nextNumber = self.nextNumber % Authority.kMaxNumber + 1
    self:tellPlayers()

    self.loss = nil
    local returned = self.returning[player]
    self.returning[player] = nil
    if not returned then
        session.signals.joined:emit({player = player, data = asked})
    end
end

function Authority:readPing(player, entry, reader)
    local time = reader:time()
    if not reader:finished() then
        return false
    end
    self.session:send(player, Packet.pong(entry.number, time, self.session.clock.preciseStep), Packet.kUnreliable)
    return true
end

-- Hears a call of a player and tells whether its packet kept the protocol. A call about an object that left meanwhile, that changed its owner or that the player does not receive reaches nobody, since the player could not know yet.
function Authority:readCall(player, reader)
    local session = self.session
    local step = reader:time()
    local call = session.calls[reader:u8()]
    local object = reader:u32()
    local arguments = reader:rest()
    if reader.failed or call == nil or call.caller == 'authority' or (call.caller == 'owner' and object == 0) then
        return false
    end
    local decoded, value = session:decode(arguments)
    if not decoded then
        return false
    end

    if object ~= 0 and not (self.state:hasObject(object) and self.state:isRelevant(object, player)) then
        return true
    end
    if call.caller == 'owner' and self.state:owner(object) ~= player then
        return true
    end
    session:hear(call, player, object ~= 0 and object or nil, value, math.min(step, session.clock.preciseStep))
    return true
end

-- Makes a call of the app of the authority. One that belongs to the players runs here alone, and one of the authority goes to the players and is heard here too. Returns the sentence that says what is wrong with the call, or nothing.
function Authority:call(call, object, player, arguments)
    local session = self.session
    local localPlayer = session.peer.localPlayer
    local step = session.step + 1
    local _, value = session:decode(arguments)

    if call.caller ~= 'authority' then
        if player ~= nil then
            return string.format('Only a call of the authority takes the option "player", and "%s" is not one.', call.name)
        end
        local owner = object and self.state:owner(object)
        if call.caller == 'owner' and owner ~= nil and owner ~= localPlayer then
            return string.format('The call "%s" belongs to the owner of the object %d, which is the player %d.', call.name, object, owner)
        end
        session:hear(call, localPlayer, object, value, step)
        return nil
    end

    if player ~= nil and player ~= localPlayer and not self.players[player] then
        return string.format('The player %s is not in the match.', tostring(player))
    end
    if player ~= localPlayer then
        -- An object that the simulation removes right after the call still reaches the players that have it now.
        local had = {}
        for _, other in ipairs(object and self.order or {}) do
            had[other] = self.state:isRelevant(object, other)
        end
        session.outgoing[#session.outgoing + 1] = {call = call, object = object, player = player, had = had, body = Packet.callBody(step, call.index, object or 0, arguments)}
    end
    if player == nil or player == localPlayer then
        session:hear(call, localPlayer, object, value, step)
    end
    return nil
end

-- Sends the calls that were made since the last packets of the state, each one to the players that it is for and that receive its object.
function Authority:sendCalls()
    local session = self.session
    if #session.outgoing == 0 then
        return
    end
    for _, item in ipairs(session.outgoing) do
        for _, player in ipairs(self.order) do
            local meant = item.player == nil or item.player == player
            if meant and self:receives(player, item) then
                session:send(player, Packet.header(Packet.kCall, self.players[player].number) .. item.body, item.call.channel)
            end
        end
    end
    session.outgoing = {}
end

function Authority:receives(player, item)
    if item.object == nil or item.had[player] then
        return true
    end
    return self.state:hasObject(item.object) and self.state:isRelevant(item.object, player)
end

return Authority
