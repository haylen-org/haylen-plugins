-- A match of the tests: the authority and its players over a local network of the engine, played frame by frame at a fixed rate. The authority moves units in every step, and each player keeps the units that it shows in tables that its replicator fills, with everything that it heard.
local net = require('haylen.net')
local networkReplication = require('network-replication')
local Cable = require('cable')

local Match = {}
Match.__index = Match

Match.kFrame = 1 / 60
Match.kNetworkOptions = {latency = true, jitter = true, loss = true, seed = true}
Match.kTypes = {
    {
        name = 'unit',
        fields = {
            {name = 'x', min = -1000, max = 1000, precision = 0.01, interpolate = true},
            {name = 'health', kind = 'integer', min = 0, max = 100, initial = 100, notify = true},
            {name = 'aim', kind = 'integer', min = 0, max = 1000, writer = 'owner'},
        },
    },
}
Match.kCalls = {
    {name = 'explode'},
    {name = 'spark', reliable = false},
    {name = 'fire', caller = 'owner'},
    {name = 'cheer', caller = 'anyone'},
}
Match.kEvents = {'started', 'joined', 'away', 'returned', 'left', 'refused', 'created', 'removed', 'changed', 'ownerChanged', 'migrated', 'ended', 'message'}

-- Makes a match of an authority and `options.players` other players, members of the network when `options.members` is true and otherwise the clients of a server. The options of the network go to it, and the others to the session of the authority.
function Match.new(options)
    local networkOptions = {}
    local sessionOptions = {}
    for key, value in pairs(options) do
        if Match.kNetworkOptions[key] then
            networkOptions[key] = value
        elseif key ~= 'players' and key ~= 'members' and key ~= 'migration' then
            sessionOptions[key] = value
        end
    end

    local self = setmetatable({network = net.newLocalNetwork(networkOptions), players = {}, frozen = {}, cables = {}, units = {}, members = options.members, migration = options.migration}, Match)
    self.host = self:addPlayer(sessionOptions)
    for _ = 1, options.players do
        self:addPlayer({returnTime = options.returnTime})
    end
    return self
end

-- Adds a player to the network with a session of its own, whose options replace those of the match. The first one is the authority.
function Match:addPlayer(options)
    local role = self.members and 'member' or (self.host and 'client' or 'server')
    local player = {peer = Cable.new(self.network:addPeer(role))}
    self.players[#self.players + 1] = player
    self.cables[#self.cables + 1] = player.peer
    self:open(player, options)
    return player
end

-- Opens a new session of a player on its peer.
function Match:open(player, options)
    local sessionOptions = {peer = player.peer, types = Match.kTypes, calls = Match.kCalls}
    if self.members then
        sessionOptions.authority = 1
        sessionOptions.migration = self.migration
    end
    for key, value in pairs(options) do
        sessionOptions[key] = value
    end

    player.shown = {}
    player.heard = {}
    player.calls = {}
    for _, name in ipairs(Match.kEvents) do
        player.heard[name] = {}
    end
    if player == self.host or (self.host == nil and #self.players == 1) then
        local step = sessionOptions.step
        sessionOptions.step = function(number)
            self:move()
            if step then
                step(number)
            end
        end
    end

    local session = networkReplication.newSession(sessionOptions)
    player.session = session
    for _, name in ipairs(Match.kEvents) do
        session:on(name, function(event) player.heard[name][#player.heard[name] + 1] = event end)
    end
    session:on('created', function(event)
        player.shown[event.object] = {}
        session.replicator:bind(event.object, player.shown[event.object])
    end)
    session:on('removed', function(event) player.shown[event.object] = nil end)
    for _, call in ipairs(sessionOptions.calls) do
        session:onCall(call.name, function(event)
            player.calls[#player.calls + 1] = {name = call.name, player = event.player, object = event.object, arguments = event.arguments, step = event.step, shown = player.shown[event.object], viewStep = session.viewStep}
        end)
    end
end

-- Moves every unit that has a pace, as the simulation of the authority.
function Match:move()
    for _, unit in pairs(self.units) do
        unit.x = unit.x + unit.pace
        if unit.x > 900 or unit.x < -900 then
            unit.pace = -unit.pace
        end
    end
end

function Match:addUnit(options)
    local state = self.host.session.replicator
    local unit = {x = 0, health = 100, aim = 0, pace = options and options.pace or 0}
    unit.object = state:addObject('unit', {owner = options and options.owner, groups = options and options.groups or 0})
    state:bind(unit.object, unit)
    self.units[unit.object] = unit
    return unit
end

function Match:removeUnit(unit)
    self.units[unit.object] = nil
    self.host.session.replicator:removeObject(unit.object)
end

function Match:play(frames)
    for _ = 1, frames do
        self.network:advance(Match.kFrame)
        for index, player in ipairs(self.players) do
            if not self.frozen[index] and player.session.state ~= 'ended' then
                player.session:update(Match.kFrame)
            end
        end
    end
end

-- Plays until a condition holds, and fails with what the test waited for when it does not within the frames.
function Match:waitFor(meaning, condition, frames)
    for _ = 1, frames or 600 do
        if condition() then
            return
        end
        self:play(1)
    end
    error('The match did not reach this within its frames: ' .. meaning .. '.', 2)
end

-- Plays until every player that is in the match runs.
function Match:start()
    self:waitFor('every player runs', function()
        for _, player in ipairs(self.players) do
            if player.session.state ~= 'running' then
                return false
            end
        end
        return true
    end)
end

-- Stops the units, waits until the news of it reached everyone and checks that every player shows what the authority holds.
function Match:checkAgreement()
    for _, unit in pairs(self.units) do
        unit.pace = 0
    end
    self:play(180)

    for index = 2, #self.players do
        local shown = self.players[index].shown
        local count = 0
        for object, unit in pairs(self.units) do
            count = count + 1
            assert(shown[object], 'The player ' .. index .. ' does not show the object ' .. object .. '.')
            assert(math.abs(shown[object].x - unit.x) < 0.02, 'The player ' .. index .. ' shows the object ' .. object .. ' at ' .. shown[object].x .. ' instead of ' .. unit.x .. '.')
            assert(shown[object].health == unit.health, 'The player ' .. index .. ' shows the health ' .. shown[object].health .. ' instead of ' .. unit.health .. '.')
        end
        for _ in pairs(shown) do
            count = count - 1
        end
        assert(count == 0, 'The player ' .. index .. ' shows objects that the authority does not hold.')
    end
end

-- The arguments of the calls of a name that a player heard, in their order.
function Match.arguments(player, name)
    local values = {}
    for _, call in ipairs(player.calls) do
        if call.name == name then
            values[#values + 1] = call.arguments
        end
    end
    return values
end

return Match
