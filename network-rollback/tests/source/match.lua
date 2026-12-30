-- A match of the tests: every player of a local network of the engine with a game, snapshots and a session of its own, played frame by frame at a fixed rate with commands that each player changes every few frames, so the predictions of the others miss and the sessions roll back.
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')
local networkRollback = require('network-rollback')
local Cable = require('cable')
local Game = require('game')

local Match = {}
Match.__index = Match

Match.kFrame = 1 / 60
Match.kNetworkOptions = {latency = true, jitter = true, loss = true, seed = true}

-- Makes a match of `options.players` players, members of the network or a server with its clients when `options.server` is true. The other options go to the network or to the sessions.
function Match.new(options)
    local networkOptions = {}
    local sessionOptions = {}
    for key, value in pairs(options) do
        if Match.kNetworkOptions[key] then
            networkOptions[key] = value
        elseif key ~= 'players' and key ~= 'server' then
            sessionOptions[key] = value
        end
    end

    local self = setmetatable({frame = 0, network = net.newLocalNetwork(networkOptions), players = {}, frozen = {}}, Match)
    local peers = {}
    local ids = {}
    for slot = 1, options.players do
        local role = 'member'
        if options.server then
            role = slot == 1 and 'server' or 'client'
        end
        peers[slot] = Cable.new(self.network:addPeer(role))
        ids[slot] = peers[slot].localPlayer
    end

    self.cables = peers
    for slot = 1, options.players do
        self.players[slot] = self:addPlayer(slot, peers[slot], ids, sessionOptions)
    end
    return self
end

function Match:addPlayer(slot, peer, ids, sessionOptions)
    local game = Game.new(#ids)
    local states = snapshots.newSnapshots()
    game:join(states)
    local player = {slot = slot, peer = peer, game = game, desyncs = {}, stalls = 0, resumes = 0, away = {}, returned = {}}

    local options = {peer = peer, players = ids, snapshots = states}
    for key, value in pairs(sessionOptions) do
        options[key] = value
    end
    options.step = function(step, commands) game:step(step, commands) end

    player.session = networkRollback.newSession(options)
    player.session:on('desync', function(report) player.desyncs[#player.desyncs + 1] = report end)
    player.session:on('ended', function(ending) player.ending = ending end)
    player.session:on('away', function(event) player.away[#player.away + 1] = event end)
    player.session:on('returned', function(event) player.returned[#player.returned + 1] = event end)
    player.session:on('stalled', function() player.stalls = player.stalls + 1 end)
    player.session:on('resumed', function() player.resumes = player.resumes + 1 end)
    return player
end

-- The command of a player in a frame, one byte that changes every nine frames.
function Match.command(slot, frame)
    local value = ((frame // 9) * 2654435761 + slot * 40503) % 32
    return string.char(value)
end

-- Plays frames, where `command` gives the command of a player in a frame, the changing one by default.
function Match:play(frames, command)
    command = command or Match.command
    for _ = 1, frames do
        self.frame = self.frame + 1
        self.network:advance(Match.kFrame)
        for slot, player in ipairs(self.players) do
            if not self.frozen[slot] and player.session.state ~= 'ended' then
                player.session:update(Match.kFrame, command(slot, self.frame))
            end
        end
    end
end

-- Plays with a command that never changes until every player confirmed `steps` steps, so the predictions settle.
function Match:settle(steps)
    for _ = 1, 600 do
        local done = true
        for _, player in ipairs(self.players) do
            done = done and player.session.confirmedStep >= steps
        end
        if done then
            return
        end
        self:play(1, function() return '' end)
    end
    error('The players of the match did not confirm ' .. steps .. ' steps within 600 frames.')
end

-- Checks that every player reached the same state at the last step that all of them confirmed, the same state as a simulation that knew every command from the start, with the same commands in every step, and returns that step.
function Match:checkAgreement()
    local final = math.maxinteger
    for _, player in ipairs(self.players) do
        final = math.min(final, player.session.confirmedStep, player.session.step)
    end
    assert(final > 0, 'The players confirmed no step.')

    local first = self.players[1]
    for _, player in ipairs(self.players) do
        assert(#player.desyncs == 0, 'The player ' .. player.slot .. ' reported a desync.')
        assert(player.game.unmarked == 0, 'The session ran a step of the player ' .. player.slot .. ' without marking it as a step of the simulation.')
        assert(player.game.log[final] == first.game.log[final], 'The players 1 and ' .. player.slot .. ' reached different states at the step ' .. final .. '.')
        for step = 0, final - 1 do
            for slot = 1, #self.players do
                assert(player.game.commandsByStep[step][slot] == first.game.commandsByStep[step][slot], 'The players 1 and ' .. player.slot .. ' played different commands at the step ' .. step .. '.')
            end
        end
    end

    local reference = Game.new(#self.players)
    for step = 0, final - 1 do
        reference:advance(first.game.commandsByStep[step])
    end
    assert(reference:describe() == first.game.log[final], 'The players reached another state than a simulation that knew every command.')
    return final
end

function Match:rollbacks()
    local count = 0
    for _, player in ipairs(self.players) do
        count = count + player.session.rollbacks
    end
    return count
end

return Match
