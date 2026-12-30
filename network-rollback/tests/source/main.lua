-- The tests of the Network Rollback plugin, which "haylen app build tests --target player" builds and the headless player runs. Each test plays a match of several players in this app over the local network of the engine, and the app quits with the status 1 when a test fails.
local haylen = require('haylen')
local Cable = require('cable')
local Match = require('match')

local Tests = {}

Tests.cases = {}

function Tests.add(name, run)
    Tests.cases[#Tests.cases + 1] = {name = name, run = run}
end

Tests.add('Players on a network without latency agree on every step', function()
    local match = Match.new({players = 2})
    match:play(600)
    match:settle(600)
    match:checkAgreement()
end)

Tests.add('Players with latency and jitter roll back and agree on every step', function()
    local match = Match.new({players = 2, latency = 0.08, jitter = 0.03, seed = 7})
    match:play(900)
    match:settle(900)
    match:checkAgreement()
    assert(match:rollbacks() > 0, 'The match rolled back no step, so the latency tested nothing.')
    for _, player in ipairs(match.players) do
        assert(player.game.resimulated > 0, 'The player ' .. player.slot .. ' played no step again while the snapshots marked the steps as played again.')
    end
end)

Tests.add('Three players over a network that loses a quarter of the packets agree on every step', function()
    local match = Match.new({players = 3, latency = 0.05, jitter = 0.02, loss = 0.25, seed = 11})
    match:play(900)
    match:settle(900)
    match:checkAgreement()
end)

Tests.add('A server relays the commands of its clients, and every player agrees', function()
    local match = Match.new({players = 3, server = true, latency = 0.04, jitter = 0.01, loss = 0.1, seed = 3})
    match:play(900)
    match:settle(900)
    match:checkAgreement()
end)

Tests.add('Late commands of a frozen player stall the others, which then agree with it', function()
    local match = Match.new({players = 2, latency = 0.03, maxPrediction = 6})
    match:play(300)
    match.frozen[2] = true
    match:play(40)
    match.frozen[2] = nil
    match:play(300)
    match:settle(700)
    match:checkAgreement()
    local first = match.players[1]
    assert(first.stalls > 0 and first.resumes > 0, 'The player 1 did not stall while the player 2 sent nothing, or did not resume.')
end)

Tests.add('A desync ends the match and names the part that differs', function()
    local match = Match.new({players = 2, latency = 0.02, desync = 'end', hashInterval = 10})
    match:play(200)
    match.players[2].game.broken = true
    match:play(200)
    local first = match.players[1]
    assert(#first.desyncs > 0, 'The player 1 reported no desync.')
    assert(first.desyncs[1].parts[1].name == 'game', 'The desync named the part "' .. tostring(first.desyncs[1].parts[1].name) .. '" instead of "game".')
    assert(first.ending and first.ending.reason == 'desync', 'The match did not end with the reason "desync".')
end)

Tests.add('A player that leaves ends the match of the others', function()
    local match = Match.new({players = 3, latency = 0.02})
    match:play(200)
    local leaving = match.players[3]
    local id = leaving.peer.localPlayer
    leaving.peer:close()
    match.frozen[3] = true
    match:play(30)
    for slot = 1, 2 do
        local ending = match.players[slot].ending
        assert(ending and ending.reason == 'playerLeft' and ending.player == id, 'The player ' .. slot .. ' did not end its match when the player 3 left.')
    end
end)

-- Loses the connection of a player for a while and checks that the match stood still and went on from the same step with the same state.
function Tests.loseAndReturn(options, lost, frames)
    local match = Match.new(options)
    match:play(300)
    Cable.lose(match.cables, lost)
    match:play(60)
    local steps = {}
    for slot, player in ipairs(match.players) do
        assert(#player.away > 0, 'The player ' .. slot .. ' did not hear that the match waits.')
        steps[slot] = player.session.step
    end

    match:play(frames)
    for slot, player in ipairs(match.players) do
        assert(player.session.state == 'running' and player.session.step == steps[slot], 'The match of the player ' .. slot .. ' did not stand still.')
    end

    Cable.bring(match.cables, lost, true)
    match:play(300)
    for slot, player in ipairs(match.players) do
        assert(#player.returned == #player.away and #player.session:awayPlayers() == 0, 'The player ' .. slot .. ' did not hear that everybody is back.')
        assert(player.session.step >= steps[slot] + 240 and player.session.step <= steps[slot] + 330, 'The match of the player ' .. slot .. ' went on for ' .. player.session.step - steps[slot] .. ' steps in 300 frames.')
    end
    match:settle(steps[1] + 240)
    match:checkAgreement()
    return match
end

Tests.add('Two players go on from the same step after a connection was lost for 40 seconds', function()
    local match = Tests.loseAndReturn({players = 2, latency = 0.04, jitter = 0.01, seed = 5}, 2, 2400)
    local away = match.players[1].away[1]
    assert(away.player == 2 and away.returnTime == 60, 'The event "away" does not name the player and its time.')
end)

Tests.add('The first player comes back to the match whose time it keeps', function()
    Tests.loseAndReturn({players = 2, latency = 0.04, jitter = 0.01, seed = 5}, 1, 900)
end)

Tests.add('The clients of a server wait for one of them and go on together', function()
    Tests.loseAndReturn({players = 3, server = true, latency = 0.03, seed = 8, timeout = 0.5}, 3, 900)
end)

Tests.add('A player that only went silent comes back to the match', function()
    local match = Match.new({players = 2, latency = 0.03, timeout = 1})
    match:play(300)
    match.frozen[2] = true
    match:play(600)
    local first = match.players[1]
    assert(first.session.state == 'running' and first.session:awayPlayers()[1] == 2, 'The match does not wait for the silent player.')
    match.frozen[2] = nil
    match:play(300)
    assert(#first.returned == 1, 'The player 1 did not hear that the silent player is back.')
    match:settle(500)
    match:checkAgreement()
end)

Tests.add('The match ends once the time of a player that is away ran out', function()
    local match = Match.new({players = 3, server = true, latency = 0.03, timeout = 0.5, returnTime = 3})
    match:play(200)
    Cable.lose(match.cables, 3)
    match:play(150)
    assert(not match.players[1].ending, 'The match ended before the time ran out.')
    match:play(120)
    local ending = match.players[1].ending
    assert(ending and ending.reason == 'timeout' and ending.player == 3 and string.find(ending.message, 'did not come back within 3 seconds', 1, true), 'The server did not end the match with the reason "timeout".')
    for slot = 2, 3 do
        assert(match.players[slot].ending, 'The match of the player ' .. slot .. ' did not end.')
    end
end)

Tests.add('A player that is gone for good or that came back as a new one ends the match', function()
    for _, act in ipairs({Cable.forget, function(cables, player) Cable.bring(cables, player, false) end}) do
        local match = Match.new({players = 2, latency = 0.03})
        match:play(200)
        Cable.lose(match.cables, 2)
        match:play(60)
        act(match.cables, 2)
        match:play(10)
        local ending = match.players[1].ending
        assert(ending and ending.reason == 'playerLeft' and ending.player == 2, 'The match did not end when the player 2 was gone.')
    end
end)

Tests.add('A match that waits for nobody ends with the lost connection', function()
    local match = Match.new({players = 2, returnTime = 0})
    match:play(200)
    Cable.lose(match.cables, 2)
    match:play(5)
    assert(match.players[1].ending.reason == 'playerLeft' and #match.players[1].away == 0, 'The match waited although "returnTime" is 0.')
end)

function Tests.main()
    local failures = 0
    for _, case in ipairs(Tests.cases) do
        local passed, message = pcall(case.run)
        if passed then
            print('Passed: ' .. case.name .. '.')
        else
            failures = failures + 1
            print('Failed: ' .. case.name .. '. ' .. tostring(message))
        end
    end
    print(string.format('%d of %d tests of the Network Rollback plugin passed.', #Tests.cases - failures, #Tests.cases))
    haylen.quit({status = failures == 0 and 0 or 1})
end

Tests.main()
