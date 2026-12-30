-- The side of a player that plays its own moves at once. It runs its commands some steps ahead of the authority, so each one arrives before the authority runs its step, keeps what it predicted in every step, and once the state of the authority differs from that it takes the snapshot of that step back, writes what the authority says and plays its commands since then again.
local snapshots = require('haylen.snapshots')
local Packet = require('network-prediction.packet')
local Values = require('network-prediction.values')

local Client = {}
Client.__index = Client

-- The steps by which a command comes early beside what the latency and the jitter of the network need.
Client.kMargin = 1

-- The commands that one packet repeats at most, and the steps before the newest one of the authority that a correction still reaches.
Client.kRepeated = 32
Client.kKept = 16

function Client.new(session)
    -- The commands and their lag by step, and the objects that the authority says rest as this player has them.
    return setmetatable({session = session, commands = {}, given = {}, held = {}, reported = 0, received = 0, sent = 0, floor = 0, away = false}, Client)
end

function Client:check(player)
    return string.format('The player %d joined a player that does not decide the state.', player)
end

function Client:left()
    -- The session of the match ends with the authority.
end

-- Stands still while the match waits for the authority, since nobody hears the commands of this player or corrects what it predicts.
function Client:setAway(_, away)
    self.away = away
end

function Client:update()
    -- The commands of this player run once the session of the match read what arrived.
end

function Client:started(event)
    local session = self.session
    session.lead = session.match.clock.inputDelay + Client.kMargin
    self.reported = event.step
    self.received = event.step
    self:moveTo(math.max(event.step + 1, self:target()))
end

-- Starts to predict from a step anew, with the state as it is now.
function Client:moveTo(step)
    local session = self.session
    session.step = step
    session.states:discard(step + 1)
    session.states:save(step + 1)
    self.floor = step
    self.sent = math.max(self.sent, step)
    for _, entry in pairs(session.entries) do
        entry.records = {}
        self:record(entry, step)
    end
end

-- The step that this player runs now, so far ahead of the authority that its commands arrive in time. The clock follows the network and the margins that the authority reports.
function Client:target()
    return self.session.match.clock.inputStep + Client.kMargin
end

function Client:readPacket(player, version, kind, number, reader)
    local session = self.session
    if player ~= session.match.authority or number ~= session.number or version ~= Packet.kVersion or kind ~= Packet.kReport then
        return
    end
    local step = reader:read('<I4', 4)
    local received = reader:read('<I4', 4)
    local margin = reader:read('<b', 1)
    local held = {}
    while reader:hasMore() do
        held[#held + 1] = reader:read('<I4', 4)
    end
    if reader.failed or step < self.reported then
        return
    end

    self.reported = step
    self.received = math.max(self.received, received)
    self.session.match.clock:addArrival(margin)
    for _, object in ipairs(held) do
        self.held[object] = step
    end
end

function Client:finish(dt, command)
    local session = self.session
    session.lead = session.match.clock.inputDelay + Client.kMargin
    self:fadeOffsets(dt)
    if self.away then
        session.stalled = true
        session.alpha = 0
        return
    end
    self:correct()
    self:catchUp(dt, command)
    self:run(self:target(), command)
    self:send()
    self:forget()
    session.alpha = session.stalled and 0 or session.match.clock.preciseStep % 1
end

-- Hands each field of an object to who writes it on this machine: the prediction those that the authority decides and this player predicts, and the replicator every other one, which it shows some steps in the past or takes from the target as the owner.
function Client:bound(entry)
    local session = self.session
    local replicator = session.match.replicator
    local owned = replicator:owner(entry.object) == session.match.peer.localPlayer
    local predicted = {}
    replicator:unbind(entry.object)
    for name, target in pairs(entry.targets) do
        local field = entry.type.byName[name]
        local received = field.audience == 'everyone' or owned == (field.audience == 'owner')
        if (owned or entry.type.predicted) and not (owned and field.byOwner) then
            predicted[name] = received and field or nil
        else
            replicator:bind(entry.object, target, {name})
        end
    end

    local before = entry.predicted
    entry.predicted = predicted
    for name, field in pairs(predicted) do
        if before[name] == nil then
            entry.targets[name][name] = Values.copy(field.kind, replicator:newestValue(entry.object, name))
        end
    end
    if next(predicted) or next(before) then
        self:moveTo(session.step)
    end
end

-- The view of an object goes from the past to the step of this player as it becomes the owner, and back as it stops, which fades in like a correction.
function Client:ownerChanged(entry)
    local shown = {}
    for name in pairs(entry.targets) do
        local field = entry.type.byName[name]
        if Client.isSmooth(field) then
            shown[field] = self:view(entry, field)
        end
    end

    self:bound(entry)
    entry.offsets = {}
    for field, value in pairs(shown) do
        self:keepOffset(entry, field, value, self:view(entry, field))
    end
end

-- A snapshot of an earlier step holds the object that left, so no correction goes back past this step.
function Client:unbound(entry)
    self.held[entry.object] = nil
    if next(entry.predicted) then
        self:moveTo(self.session.step)
    end
end

function Client:record(entry, step)
    local values = {}
    for name, field in pairs(entry.predicted) do
        values[name] = Values.copy(field.kind, entry.targets[name][name])
    end
    entry.records[step] = values
end

-- Reads the newest state that the authority says about an object, with the step it belongs to. A state that the authority reports as still current counts for the step of the report.
function Client:readTruth(entry)
    local replicator = self.session.match.replicator
    local newest = replicator:newestStep(entry.object)
    if newest == nil then
        return
    end
    if self.held[entry.object] == self.reported then
        newest = math.max(newest, self.reported)
    end
    if entry.truth and entry.truth.step >= newest then
        return
    end

    local values = {}
    for name in pairs(entry.predicted) do
        values[name] = replicator:newestValue(entry.object, name)
    end
    entry.truth = {step = newest, values = values}
    return entry.truth
end

function Client.isWrong(entry, step)
    local record = entry.records[step]
    if record == nil then
        return false
    end
    for name, field in pairs(entry.predicted) do
        if Values.differ(field.kind, record[name], entry.truth.values[name], field.tolerance) then
            return true
        end
    end
    return false
end

-- Compares what arrived with what this player predicted for the same steps, and plays the steps from the first wrong one again.
function Client:correct()
    local session = self.session
    local first, ahead
    for _, entry in pairs(session.entries) do
        local truth = next(entry.predicted) and self:readTruth(entry)
        if truth and truth.step > session.step then
            ahead = math.max(ahead or 0, truth.step)
        elseif truth and truth.step >= self.floor and Client.isWrong(entry, truth.step) then
            first = math.min(first or truth.step, truth.step)
        end
    end

    if ahead then
        self:jump(math.max(ahead, self:target()))
    elseif first then
        self:replay(first)
    end
end

-- Takes the state of the authority as it is and goes on from there, when this player fell behind it or ran too far.
function Client:jump(step)
    for _, entry in pairs(self.session.entries) do
        entry.offsets = {}
        for name, field in pairs(entry.predicted) do
            entry.targets[name][name] = Values.copy(field.kind, self.session.match.replicator:newestValue(entry.object, name))
        end
    end
    self:moveTo(step)
end

function Client:replay(first)
    local session = self.session
    local states = session.states
    local shown = self:readShown()
    local others = self:readOthers()
    states:restore(first + 1)
    for _, item in ipairs(others) do
        item.target[item.name] = item.value
    end
    for _, entry in pairs(session.entries) do
        for name, field in pairs(entry.predicted) do
            local target, value = entry.targets[name], entry.records[first][name]
            if Values.differ(field.kind, target[name], value, 0) then
                target[name] = Values.copy(field.kind, value)
            end
        end
    end
    self:takeTruth(first)
    states:save(first + 1)

    local guard <close> = setmetatable({}, {__close = function() snapshots.setResimulating(false) end})
    snapshots.setResimulating(true)
    for step = first + 1, session.step do
        self:runStep(step)
        self:takeTruth(step)
        states:save(step + 1)
    end

    session.corrections = session.corrections + 1
    session.lastCorrection = session.step - first
    self:keepShown(shown)
    session.signals.corrected:emit({step = first, steps = session.step - first})
end

-- Reads the values that the prediction does not write, such as the places of the other players, which a snapshot takes back although they are no part of what plays again.
function Client:readOthers()
    local others = {}
    for _, entry in pairs(self.session.entries) do
        for name, target in pairs(entry.targets) do
            if not entry.predicted[name] and target[name] ~= nil then
                others[#others + 1] = {target = target, name = name, value = Values.copy(entry.type.byName[name].kind, target[name])}
            end
        end
    end
    return others
end

-- Writes the state of the authority into the objects whose prediction of a step it contradicts.
function Client:takeTruth(step)
    for _, entry in pairs(self.session.entries) do
        if entry.truth and entry.truth.step == step and Client.isWrong(entry, step) then
            for name, field in pairs(entry.predicted) do
                entry.targets[name][name] = Values.copy(field.kind, entry.truth.values[name])
            end
            self:record(entry, step)
        end
    end
end

function Client:runStep(step)
    local session = self.session
    session.stepFunction(step, {[session.match.peer.localPlayer] = self.commands[step].command})
    for _, entry in pairs(session.entries) do
        if next(entry.predicted) then
            self:record(entry, step)
        end
    end
end

-- Runs the steps beyond the time of the frame, such as the ones that a late command adds to the lead, and fades them in like a correction, so the objects of the player never leap ahead.
function Client:catchUp(dt, command)
    local session = self.session
    local last = self:target() - math.ceil(dt * session.match.clock.stepRate) - 1
    if last > session.step then
        local shown = self:readShown()
        self:run(last, command)
        self:keepShown(shown)
    end
end

-- Runs the new steps up to `target` with the command of this frame. A player that hears nothing of the authority for too long waits, since nobody corrects what it predicts.
function Client:run(target, command)
    local session = self.session
    if math.abs(target - session.step) > session.maxPrediction then
        self:jump(math.max(target, session.match.step + 1))
    end

    session.stalled = false
    for step = session.step + 1, target do
        if step - self.reported > session.maxPrediction then
            session.stalled = true
            return
        end
        self.commands[step] = {command = command, lag = step - session.match.viewStep}
        self:runStep(step)
        session.step = step
        session.states:save(step + 1)
    end
end

-- Sends the commands that the authority does not have yet, the newest ones first in line when they do not fit one packet.
function Client:send()
    local session = self.session
    if session.step <= self.sent then
        return
    end
    self.sent = session.step

    local room = session.match.peer:maxMessageSize('unreliable') - Packet.kLeadSize
    local first = session.step
    room = room - Packet.kItemSize - #self.commands[first].command
    local oldest = math.max(self.received + 1, session.step - Client.kRepeated + 1)
    while first > oldest and self.commands[first - 1] and room >= Packet.kItemSize + #self.commands[first - 1].command do
        first = first - 1
        room = room - Packet.kItemSize - #self.commands[first].command
    end
    session.match.peer:send(session.match.authority, Packet.commands(session.number, self.commands, first, session.step), Packet.kUnreliable)
end

-- Forgets the steps that no correction reaches anymore.
function Client:forget()
    local session = self.session
    local before = math.max(self.floor, math.min(self.reported, session.step) - Client.kKept)
    session.states:discard(before + 1)
    self:forgetSteps(self.commands, before)
    for _, entry in pairs(session.entries) do
        self:forgetSteps(entry.records, before)
    end
end

function Client:forgetSteps(steps, before)
    for step in pairs(steps) do
        if step < before then
            steps[step] = nil
        end
    end
end

-- Reads where each predicted value shows now, so a correction moves nothing on the screen at once.
function Client:readShown()
    local shown = {}
    for _, entry in pairs(self.session.entries) do
        for name, field in pairs(entry.predicted) do
            if Client.isSmooth(field) then
                shown[#shown + 1] = {entry = entry, field = field, value = self:withOffset(entry, field, entry.targets[name][name])}
            end
        end
    end
    return shown
end

function Client.isSmooth(field)
    return field.interpolate and field.kind ~= 'color'
end

function Client:withOffset(entry, field, value)
    local offset = entry.offsets[field.name]
    return offset and Values.apply(field.kind, value, offset) or Values.copy(field.kind, value)
end

function Client:keepShown(shown)
    for _, item in ipairs(shown) do
        self:keepOffset(item.entry, item.field, item.value, item.entry.targets[item.field.name][item.field.name])
    end
end

-- Keeps the way from a value to where it showed, unless that is so far that the type of the object shows it as a jump.
function Client:keepOffset(entry, field, shown, value)
    local far = field.snapDistance > 0 and Values.distance(field.kind, shown, value) >= field.snapDistance
    entry.offsets[field.name] = self.session.smoothing > 0 and not far and Values.offset(field.kind, shown, value) or nil
end

function Client:fadeOffsets(dt)
    local smoothing = self.session.smoothing
    local share = smoothing > 0 and math.exp(-dt / smoothing) or 0
    for _, entry in pairs(self.session.entries) do
        for name, offset in pairs(entry.offsets) do
            entry.offsets[name] = Values.fade(entry.type.byName[name].kind, offset, share)
        end
    end
end

-- Returns the value to draw, a predicted one between the last two steps and every other one as the match shows it, with what is left of the last correction.
function Client:view(entry, field)
    local session = self.session
    if not entry.predicted[field.name] then
        return self:withOffset(entry, field, session.match.replicator:value(entry.object, field.name))
    end
    local value = entry.targets[field.name][field.name]
    local before = entry.records[session.step - 1]
    if not field.interpolate then
        return Values.copy(field.kind, value)
    end
    if before and not session.stalled and not (field.snapDistance > 0 and Values.distance(field.kind, before[field.name], value) >= field.snapDistance) then
        value = Values.blend(field.kind, before[field.name], value, session.alpha)
    end
    return self:withOffset(entry, field, value)
end

function Client:close()
    self.session.states:discard(self.session.step + 2)
    self.commands = {}
end

return Client
