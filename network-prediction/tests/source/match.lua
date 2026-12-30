-- A match of the tests: a server and its players over a local network of the engine, played frame by frame at a fixed rate, which the `frame` of a player lengthens for a slow machine. Every player has a runner that its commands push along a line, and all of them push one ball. The server and the players run the same step, each one on the objects that it holds.
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')
local networkPrediction = require('network-prediction')
local Cable = require('cable')

local Match = {}
Match.__index = Match

Match.kFrame = 1 / 60
Match.kNetworkOptions = {latency = true, jitter = true, loss = true, seed = true}
Match.kTypes = {
    {
        name = 'runner',
        fields = {
            {name = 'x', min = -5000, max = 5000, precision = 0.01, interpolate = true, snapDistance = 200},
            {name = 'speed', min = -50, max = 50, precision = 0.001},
            {name = 'aim', kind = 'integer', min = 0, max = 1000, writer = 'owner'},
        },
    },
    {name = 'ball', fields = {{name = 'x', min = -5000, max = 5000, precision = 0.01, interpolate = true}}},
}
Match.kEvents = {'started', 'joined', 'away', 'returned', 'left', 'refused', 'created', 'removed', 'ownerChanged', 'corrected', 'ended', 'message'}

function Match.new(options)
    local networkOptions = {}
    local sessionOptions = {}
    for key, value in pairs(options) do
        if Match.kNetworkOptions[key] then
            networkOptions[key] = value
        elseif key ~= 'players' then
            sessionOptions[key] = value
        end
    end

    local self = setmetatable({network = net.newLocalNetwork(networkOptions), players = {}, frozen = {}, cables = {}, options = sessionOptions}, Match)
    self.server = self:addPlayer('server', {})
    self.ball = self:addObject('ball', {x = 0})
    for _ = 1, options.players do
        self:addPlayer('client', {})
    end
    self:waitFor('every player runs its own runner', function() return self:isReady() end)
    return self
end

function Match:addPlayer(role, options)
    local player = {peer = Cable.new(self.network:addPeer(role)), objects = {}, predicted = {}, heard = {}, command = '', steps = 0, frame = Match.kFrame, waiting = 0}
    self.players[#self.players + 1] = player
    self.cables[#self.cables + 1] = player.peer
    local states = snapshots.newSnapshots()
    states:addTable('objects', player.predicted)

    local settings = {peer = player.peer, types = Match.kTypes, predicted = {'ball'}, commandSize = 1, snapshots = states}
    settings.step = function(step, commands) self:step(player, step, commands) end
    for _, source in ipairs({self.options, options}) do
        for key, value in pairs(source) do
            settings[key] = value
        end
    end

    local session = networkPrediction.newSession(settings)
    player.session = session
    for _, name in ipairs(Match.kEvents) do
        player.heard[name] = {}
        session:on(name, function(event) table.insert(player.heard[name], event) end)
    end
    if role == 'server' then
        session:on('joined', function(event) self:addObject('runner', {x = 0, speed = 0, aim = 0}, event.player) end)
    else
        session:on('created', function(event) self:show(player, event) end)
        session:on('ownerChanged', function(event) Match.keepPredicted(player, event.object) end)
        session:on('removed', function(event) player.objects[event.object], player.predicted[event.object] = nil, nil end)
    end
    return player
end

function Match:addObject(type, state, owner)
    local session = self.server.session
    local object = session.match.replicator:addObject(type, {owner = owner})
    state.type = type
    state.player = owner
    self.server.objects[object] = state
    session:bind(object, state, Match.namesOf(type))
    if owner then
        self.players[owner].runner = object
    end
    return object
end

function Match.namesOf(type)
    return type == 'ball' and {'x'} or {'x', 'speed', 'aim'}
end

function Match:show(player, event)
    local owner = player.session.match.replicator:owner(event.object)
    player.objects[event.object] = {type = event.type, x = 0, speed = 0, aim = 0, player = owner}
    player.session:bind(event.object, player.objects[event.object], Match.namesOf(event.type))
    Match.keepPredicted(player, event.object)
end

-- The snapshots of a player hold the objects that it predicts, since the other ones come from the server alone.
function Match.keepPredicted(player, object)
    player.predicted[object] = player.session:isPredicted(object) and player.objects[object] or nil
end

-- Runs one step of the simulation on the objects of a player: a command pushes the runner of its player, which stops at the wall of the server alone and pushes the ball that it runs into.
function Match:step(player, step, commands)
    player.steps = player.steps + 1
    player.lastStep = step
    for object, runner in pairs(player.objects) do
        local command = runner.type == 'runner' and commands[runner.player]
        if command then
            local push = command == 'r' and 1 or command == 'l' and -1 or 0
            runner.speed = runner.speed * 0.8 + push
            runner.x = runner.x + runner.speed
            if player == self.server and self.wall and runner.x > self.wall then
                runner.x = self.wall
            end
            self:pushBall(player, runner)
            if player == self.server and self.onServerStep then
                self.onServerStep(step, object, command)
            end
        end
    end
end

function Match:pushBall(player, runner)
    for _, ball in pairs(player.objects) do
        if ball.type == 'ball' and self.playBall and math.abs(ball.x - runner.x) < 20 then
            ball.x = runner.x + 20
        end
    end
end

function Match:play(frames, watch)
    for _ = 1, frames do
        self.network:advance(Match.kFrame)
        for index, player in ipairs(self.players) do
            player.waiting = player.waiting + Match.kFrame
            if not self.frozen[index] and player.session.match.state ~= 'ended' and player.waiting >= player.frame - 1e-6 then
                player.session:update(player.waiting, player.command)
                player.waiting = 0
            end
        end
        if watch then
            watch()
        end
    end
end

function Match:waitFor(meaning, condition, frames)
    for _ = 1, frames or 600 do
        if condition() then
            return
        end
        self:play(1)
    end
    error('The match did not reach this within its frames: ' .. meaning .. '.', 2)
end

function Match:isReady()
    for index = 2, #self.players do
        local player = self.players[index]
        if player.session.match.state ~= 'running' or not player.runner or not player.objects[player.runner] or not player.objects[self.ball] then
            return false
        end
    end
    return true
end

-- Lets every runner stop and checks that each player holds and shows every object where the server does.
function Match:checkAgreement()
    for _, player in ipairs(self.players) do
        player.command = ''
    end
    self:play(240)
    for index = 2, #self.players do
        local player = self.players[index]
        for object, state in pairs(player.objects) do
            local held, right = state.x, self.server.objects[object].x
            assert(math.abs(held - right) < 0.05, string.format('The player %d holds the object %d at %g, and the server at %g.', index, object, held, right))
            assert(math.abs(player.session:view(object, 'x') - right) < 0.1, 'The player ' .. index .. ' shows the object ' .. object .. ' away from where the server holds it.')
        end
    end
end

return Match
