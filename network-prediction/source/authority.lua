-- The side of the player that decides the state of a match. It keeps the commands that the players send ahead, runs every step with the command of each player for that step, and tells each player which step it ran, so the player can correct what it predicted.
local Packet = require('network-prediction.packet')
local Values = require('network-prediction.values')

local Authority = {}
Authority.__index = Authority

-- The steps ahead of the authority up to which it keeps a command, and the steps for which the last command of a player that went silent still counts.
Authority.kWindow = 240
Authority.kRepeat = 30

-- The objects that one report names, so it fits the packet of any peer.
Authority.kReportObjects = 200

function Authority.new(session)
    -- The players of the match by their IDs with the number of their session, their commands by step and what the next report tells.
    return setmetatable({session = session, players = {}, commands = {}, viewSteps = {}, reported = 0}, Authority)
end

-- Tells why the authority refuses a player whose prediction differs from its own, or nothing. The words are the ones that the player reads.
function Authority:check(player, asked)
    local session = self.session
    if type(asked) ~= 'table' or math.type(asked.number) ~= 'integer' or asked.number < 0 or asked.number > 4294967295 then
        return string.format('The player %d plays without the Network Prediction plugin. Every player of a match needs it.', player)
    end
    if asked.version ~= Packet.kVersion then
        return string.format('The player %d plays with another version of the Network Prediction plugin. Every player of a match needs the same version.', player)
    end
    if asked.commandSize ~= session.commandSize or asked.predicted ~= session.predictedNames then
        return string.format('The player %d has another "commandSize" or "predicted". Every player of a match needs the same ones.', player)
    end
    return nil
end

function Authority:add(player, number)
    self.players[player] = {number = number, commands = {}, last = {command = '', lag = 0}, missed = 0, received = self.session.match.step, heard = 0}
end

-- Holds the reports to a player that the match waits for, whose character goes on without a command.
function Authority:setAway(player, away)
    if self.players[player] then
        self.players[player].away = away
    end
end

function Authority:left(player)
    self.players[player] = nil
    self.commands[player] = nil
    self.viewSteps[player] = nil
end

function Authority:update(_, command)
    self.command = command
end

function Authority:started()
    -- The authority runs its first step with its first update.
end

-- Runs one step with the command of every player, which the session of the match calls before it captures the state.
function Authority:step(step)
    local session = self.session
    local localPlayer = session.match.peer.localPlayer
    self.commands[localPlayer] = self.command
    self.viewSteps[localPlayer] = step
    for player, entry in pairs(self.players) do
        local item = self:take(entry, step)
        self.commands[player] = item.command
        self.viewSteps[player] = math.max(step - math.min(item.lag, session.maxRewind), 0)
    end
    session.step = step
    session.stepFunction(step, self.commands)
end

-- Takes the command of a player for a step. A command that did not arrive in time is the last one again, until the player was silent for too long.
function Authority:take(entry, step)
    local item = entry.commands[step]
    entry.commands[step] = nil
    if item then
        entry.last = item
        entry.missed = 0
    else
        entry.missed = entry.missed + 1
        if entry.missed == Authority.kRepeat then
            entry.last = {command = '', lag = entry.last.lag}
        end
    end
    return entry.last
end

-- Reads the commands of a player. The ones of a step that ran already came too late, and a player that sends them far ahead gains nothing by it.
function Authority:readPacket(player, version, kind, number, reader)
    local session = self.session
    local entry = self.players[player]
    if entry == nil or entry.number ~= number or version ~= Packet.kVersion then
        return
    end
    local step = reader:read('<I4', 4)
    local count = reader:read('<B', 1)
    local items = {}
    for index = 1, kind == Packet.kCommands and count or 0 do
        items[index] = {lag = reader:read('<I2', 2) / Packet.kLagParts, command = reader:command(session.commandSize)}
    end
    if kind ~= Packet.kCommands or reader.failed or reader:hasMore() then
        session.match:disconnect(player)
        return
    end

    local now = session.match.step
    for index, item in ipairs(items) do
        local at = step + index - 1
        if at > now and at <= now + Authority.kWindow and entry.commands[at] == nil then
            entry.commands[at] = item
        end
    end

    -- A packet repeats the commands that the player does not know to have arrived, so the oldest one that is new here tells how early the player is.
    local last = step + count - 1
    if last > entry.heard then
        local margin = math.max(step, entry.heard + 1) - 1 - now
        entry.margin = math.min(entry.margin or margin, margin)
        entry.heard = last
    end
end

-- Hands the targets of an object to the replicator, which reads the fields from them in every step.
function Authority:bound(entry)
    for name, target in pairs(entry.targets) do
        self.session.match.replicator:bind(entry.object, target, {name})
    end
end

function Authority:ownerChanged()
    -- The targets hold the fields of the object whoever owns it.
end

function Authority:unbound()
    -- The replicator let go of the targets already.
end

-- Reports to every player once the state of new steps left with the update.
function Authority:finish()
    local session = self.session
    local match = session.match
    if match.step - self.reported < match.sendInterval then
        return
    end
    self.reported = match.step

    local shared, owned = self:listObjects()
    for player, entry in pairs(self.players) do
        if not entry.away then
            self:report(player, entry, shared, owned[player] or {})
        end
    end
end

-- Lists the bound objects that every player predicts and the ones that each player predicts as their owner.
function Authority:listObjects()
    local session = self.session
    local replicator = session.match.replicator
    local shared = {}
    local owned = {}
    for object, entry in pairs(session.entries) do
        if not replicator:hasObject(object) then
            session.entries[object] = nil
        elseif entry.type.predicted then
            shared[#shared + 1] = object
        else
            local owner = replicator:owner(object)
            if owner and self.players[owner] then
                owned[owner] = owned[owner] or {}
                table.insert(owned[owner], object)
            end
        end
    end
    return shared, owned
end

-- Tells a player the step that ran, the commands that arrived and the objects whose newest state it already holds, so it also corrects an object that rests here while it moves there.
function Authority:report(player, entry, shared, owned)
    local session = self.session
    local replicator = session.match.replicator
    local step = session.match.step
    local held = {}
    for _, list in ipairs({shared, owned}) do
        for _, object in ipairs(list) do
            if replicator:isConfirmed(object, player) then
                held[#held + 1] = object
            end
        end
    end

    entry.received = math.max(entry.received, step)
    while entry.commands[entry.received + 1] do
        entry.received = entry.received + 1
    end
    for first = 1, math.max(1, #held), Authority.kReportObjects do
        local last = math.min(#held, first + Authority.kReportObjects - 1)
        session.match.peer:send(player, Packet.report(entry.number, step, entry.received, entry.margin or 0, held, first, last), Packet.kUnreliable)
    end
    entry.margin = nil
end

-- Moves the objects that the player does not own to where the player saw them as it gave the command of this step, runs the function and moves them back.
function Authority:rewind(player, fn)
    local session = self.session
    local replicator = session.match.replicator
    local viewStep = self.viewSteps[player]
    if viewStep == nil then
        error(string.format('The player %s has no command in this step. Rewind for a player of the match inside the function "step".', tostring(player)), 3)
    end
    if viewStep >= session.step then
        return fn()
    end

    local moved = {}
    for object, entry in pairs(session.entries) do
        if replicator:hasObject(object) and replicator:owner(object) ~= player then
            for name, target in pairs(entry.targets) do
                local field = entry.type.byName[name]
                if field.interpolate then
                    moved[#moved + 1] = {target = target, name = name, value = Values.copy(field.kind, target[name])}
                    target[name] = replicator:valueAt(object, name, viewStep)
                end
            end
        end
    end
    local results = table.pack(pcall(fn))
    for _, item in ipairs(moved) do
        item.target[item.name] = item.value
    end
    if not results[1] then
        error(results[2], 0)
    end
    return table.unpack(results, 2, results.n)
end

function Authority:close()
    self.players = {}
end

return Authority
