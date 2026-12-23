-- The tests of the Network Rollback plugin, which "haylen app build tests --target player" builds and the headless player runs. Each test plays a match of several players in this app over the local network of the engine, and the app quits with the status 1 when a test fails.
local haylen = require('haylen')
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
