-- The tests of the Network Prediction plugin, which "haylen app build tests --target player" builds and the headless player runs. Each test plays a match of several players in this app over the local network of the engine, and the app quits with the status 1 when a test fails.
local haylen = require('haylen')
local snapshots = require('haylen.snapshots')
local networkPrediction = require('network-prediction')
local Cable = require('cable')
local Match = require('match')

local Tests = {}

Tests.cases = {}
Tests.kBadNetwork = {latency = 0.08, jitter = 0.03, loss = 0.15}

function Tests.add(name, run)
    Tests.cases[#Tests.cases + 1] = {name = name, run = run}
end

function Tests.bad(options)
    for key, value in pairs(Tests.kBadNetwork) do
        options[key] = value
    end
    return options
end

function Tests.refuses(sentence, run)
    local passed, message = pcall(run)
    assert(not passed, 'Nothing refused the call that should say: ' .. sentence)
    assert(string.find(tostring(message), sentence, 1, true), 'The error is "' .. tostring(message) .. '" instead of "' .. sentence .. '".')
end

-- Watches what a player shows of an object and keeps the largest move between two frames.
function Tests.watchMoves(player, object)
    local watch = {largest = 0}
    watch.run = function()
        local x = player.session:view(object, 'x')
        watch.largest = math.max(watch.largest, watch.last and math.abs(x - watch.last) or 0)
        watch.last = x
    end
    return watch
end

Tests.add('A player moves in the frame of its command and the server agrees without a correction', function()
    local match = Match.new({players = 1, latency = 0.1})
    match:play(240)
    local player = match.players[2]
    local before = player.session.corrections
    player.command = 'r'
    match:play(2)
    assert(player.objects[player.runner].x > 0.5, 'The runner of the player waits for the server.')
    assert(match.server.objects[player.runner].x == 0, 'The command reached the server before the network carried it.')
    match:play(120)
    assert(match.server.objects[player.runner].x > 300, 'The server does not run the commands of the player.')
    match:checkAgreement()
    assert(player.session.corrections == before, 'The player corrected itself ' .. player.session.corrections - before .. ' times although the server ran the same commands.')
end)

Tests.add('Through latency, jitter and loss every player ends where the server says and sees no jump', function()
    local match = Match.new(Tests.bad({players = 3, seed = 11}))
    match:play(120)
    local commands = {'r', 'l', '', 'r', 'r', 'l'}
    local watches = {}
    for index = 2, 4 do
        watches[index] = Tests.watchMoves(match.players[index], match.players[index].runner)
    end
    for round = 1, 24 do
        for index = 2, 4 do
            match.players[index].command = commands[(round * index) % #commands + 1]
        end
        match:play(25, function()
            for _, watch in pairs(watches) do
                watch.run()
            end
        end)
    end
    for index, watch in pairs(watches) do
        assert(watch.largest < 11, 'The runner of the player ' .. index .. ' jumped by ' .. watch.largest .. ' in one frame.')
    end
    match:checkAgreement()
end)

Tests.add('The commands of a player at 10 frames in a second reach the server in time', function()
    local match = Match.new({players = 1, latency = 0.02, jitter = 0.01, seed = 5})
    local player = match.players[2]
    player.command = 'r'
    player.frame = 0.1
    match:play(300)

    local late, steps = 0, 0
    match.onServerStep = function()
        steps = steps + 1
        late = late + (match.server.session.side.players[2].missed > 0 and 1 or 0)
    end
    match:play(600)
    assert(late < steps * 0.02, late .. ' of ' .. steps .. ' steps of the server ran without the command of the player.')
    assert(player.session.lead <= 14, 'The player runs ' .. player.session.lead .. ' steps ahead.')
end)

Tests.add('A late command sends the next ones earlier and no runner leaps for it', function()
    local match = Match.new({players = 1, latency = 0.05})
    local player = match.players[2]
    player.command = 'r'
    match:play(120)
    local lead = player.session.lead
    local watch = Tests.watchMoves(player, player.runner)
    watch.run()
    player.session.match.clock:addArrival(-4)
    match:play(60, watch.run)
    assert(player.session.lead == lead + 4, 'The player runs ' .. player.session.lead - lead .. ' steps further ahead.')
    assert(watch.largest < 11, 'The runner leapt by ' .. watch.largest .. ' in one frame.')
    match:checkAgreement()
end)

Tests.add('A player that runs into a wall of the server alone stops there, also once both rest', function()
    local match = Match.new({players = 2, latency = 0.08})
    match:play(120)
    match.wall = 60
    local player = match.players[2]
    player.command = 'r'
    match.players[3].command = 'l'
    local aim = 0
    match:play(90, function()
        aim = aim + 1
        player.objects[player.runner].aim = aim
    end)
    match:checkAgreement()
    assert(match.server.objects[player.runner].aim == aim, 'The correction took back what the player wrote itself.')
    assert(match.server.objects[player.runner].x == 60, 'The wall did not stop the runner.')
    assert(player.session.corrections > 0 and #player.heard.corrected == player.session.corrections, 'The player heard ' .. #player.heard.corrected .. ' of ' .. player.session.corrections .. ' corrections.')
    assert(not snapshots.resimulating(), 'The steps still count as played again.')
end)

Tests.add('A small push of the server fades in and a teleport shows at once', function()
    local match = Match.new({players = 1, latency = 0.05})
    match:play(120)
    local player = match.players[2]
    local watch = Tests.watchMoves(player, player.runner)
    match.server.objects[player.runner].x = 60
    match:play(60, watch.run)
    assert(watch.largest > 1 and watch.largest < 20, 'The push of 60 moved the runner by ' .. watch.largest .. ' in one frame.')
    match:checkAgreement()

    match.server.objects[player.runner].x = 1060
    match:play(60, watch.run)
    assert(watch.largest > 900, 'The teleport slid over the screen.')
    match:checkAgreement()
end)

Tests.add('A ball that every player predicts moves with the push of the player at once', function()
    local match = Match.new(Tests.bad({players = 2, seed = 3}))
    match.playBall = true
    match.server.objects[match.ball].x = 100
    match:play(180)
    local player = match.players[2]
    player.command = 'r'
    match:waitFor('the player pushes the ball', function() return player.objects[match.ball].x > 110 end)
    assert(match.server.objects[match.ball].x == 100, 'The ball waited for the server.')
    match:play(60)
    match:checkAgreement()
    assert(match.server.objects[match.ball].x > 200, 'The server did not push the ball.')
end)

Tests.add('A shot hits the target where the shooter saw it', function()
    local match = Match.new({players = 2, latency = 0.1, maxRewind = 60})
    match:play(120)
    local shooter, target = match.players[2], match.players[3]
    target.command = 'r'
    match:play(60)
    local seen, seenAt, held, rewound
    match.onServerStep = function(_, object, command)
        if object == shooter.runner and command == 'l' and not rewound then
            local state = match.server.objects[target.runner]
            held = state.x
            rewound = match.server.session:rewind(2, function() return state.x end)
            seenAt = match.server.session:viewStep(2)
            assert(state.x == held, 'The target stays where the shooter saw it.')
        end
    end
    shooter.command = 'l'
    match:play(1)
    seen = shooter.session:view(target.runner, 'x')
    shooter.command = ''
    match:play(60)
    assert(rewound, 'The shot did not reach the server.')
    assert(held - rewound > 40, 'The target moved by ' .. held - rewound .. ' alone between what the shooter saw and the server.')
    assert(math.abs(rewound - seen) < 6, 'The shooter saw the target at ' .. seen .. ', and the server moved it back to ' .. rewound .. ' in the step ' .. seenAt .. '.')

    local failed = pcall(match.server.session.rewind, match.server.session, 9, print)
    assert(not failed, 'The server moved the match back for a player that is not in it.')
end)

Tests.add('A player whose connection stops waits, and its runner on the server stops too', function()
    local match = Match.new({players = 1, latency = 0.03, maxPrediction = 20, timeout = 30})
    match:play(60)
    local player = match.players[2]
    player.command = 'r'
    match:play(60)
    match.frozen[1] = true
    match:play(60)
    assert(player.session.stalled, 'The player goes on without the server.')
    local steps = player.steps
    match:play(20)
    assert(player.steps == steps, 'The player ran steps that nobody corrects.')
    match.frozen[1] = nil
    match:play(300)
    assert(not player.session.stalled, 'The player still waits although the server is back.')

    match.frozen[2] = true
    match:play(120)
    local x = match.server.objects[player.runner].x
    match:play(60)
    assert(math.abs(match.server.objects[player.runner].x - x) < 0.01, 'The runner of a silent player runs on.')
    match.frozen[2] = nil
    match:play(300)
    match:checkAgreement()
end)

Tests.add('A player that lost the connection plays on with its runner once it is back', function()
    for _, frames in ipairs({30, 900}) do
        local match = Match.new({players = 2, latency = 0.04, jitter = 0.01, seed = 3})
        match:play(60)
        local player = match.players[2]
        player.command = 'r'
        match:play(60)
        Cable.lose(match.cables, 2)
        match:play(frames)
        assert(player.session.stalled and player.heard.away[1].player == 1, 'The player does not wait for the server.')
        assert(match.server.heard.away[1].player == 2, 'The server does not wait for the player.')
        local steps = player.steps
        match:play(20)
        assert(player.steps == steps, 'The player ran steps that nobody corrects.')

        Cable.bring(match.cables, 2, true)
        match:play(120)
        assert(#match.server.heard.returned == 1 and #player.heard.returned == 1 and not player.session.stalled, 'The player did not go on with the match.')
        assert(#match.server.heard.joined == 2 and #match.server.heard.left == 0 and match.server.objects[player.runner], 'The player lost its runner.')
        local x = match.server.objects[player.runner].x
        match:play(60)
        assert(match.server.objects[player.runner].x > x, 'The server does not run the commands of the player.')
        match:checkAgreement()
    end
end)

Tests.add('A runner that changes its owner is predicted by the new one alone', function()
    local match = Match.new({players = 2, latency = 0.05})
    match:play(120)
    local first, second = match.players[2], match.players[3]
    local runner = first.runner
    first.command = 'r'
    match:play(60)
    assert(first.session:isPredicted(runner) and not second.session:isPredicted(runner), 'The owner alone predicts its runner.')
    local watches = {Tests.watchMoves(first, runner), Tests.watchMoves(second, runner)}
    match.server.session.match.replicator:setOwner(runner, 3)
    match.server.objects[runner].player = 3
    match:waitFor('the new owner predicts the runner', function()
        watches[1].run()
        watches[2].run()
        return second.session:isPredicted(runner) and not first.session:isPredicted(runner)
    end)
    first.command = ''
    second.objects[runner].player = 3
    first.objects[runner].player = 3
    second.command = 'r'
    match:play(60, function()
        watches[1].run()
        watches[2].run()
    end)
    for _, watch in ipairs(watches) do
        assert(watch.largest < 12, 'The runner jumped by ' .. watch.largest .. ' on the screen as its owner changed.')
    end
    second.command = ''
    match:play(240)
    assert(math.abs(second.objects[runner].x - match.server.objects[runner].x) < 0.05, 'The new owner holds the runner at another place.')
    assert(math.abs(first.objects[runner].x - match.server.objects[runner].x) < 0.05, 'The earlier owner shows the runner at another place.')
end)

Tests.add('Players that do not agree on the prediction hear why, and the data of the app arrives as it is', function()
    local match = Match.new({players = 1, data = {name = 'Ada'}, accept = function(player, data) return {data = {map = 'harbor', name = data.name, player = player}} end})
    assert(match.server.heard.joined[1].data.name == 'Ada', 'The server does not read the data of the player.')
    assert(match.players[2].heard.started[1].data.map == 'harbor', 'The player does not read the data of the server.')

    local other = match:addPlayer('client', {commandSize = 4})
    match:waitFor('the server refuses the player', function() return other.heard.ended[1] end)
    assert(other.heard.ended[1].message == 'The player 3 has another "commandSize" or "predicted". Every player of a match needs the same ones.', other.heard.ended[1].message)
end)

Tests.add('The server drops a player that sends damaged commands', function()
    local match = Match.new({players = 2})
    local player = match.players[2]
    local Packet = require('network-prediction.packet')
    player.peer:send(1, Packet.header(Packet.kCommands, player.session.number) .. '\1\2\3')
    match:waitFor('the player hears the end of its match', function() return player.heard.ended[1] end)
    match:play(30)
    assert(#match.server.session.match:players() == 1 and match.players[3].session.match.state == 'running', 'The damaged packet ended the match of the others.')
end)

Tests.add('The options and the calls are checked with sentences that name them', function()
    local match = Match.new({players = 0})
    local peer = match.network:addPeer('client')
    local open = function(options)
        options.peer = peer
        options.types = options.types or Match.kTypes
        options.step = options.step or print
        return networkPrediction.newSession(options)
    end
    Tests.refuses('main.lua', function() open({commandSize = 0}) end)
    Tests.refuses('The option "commandSize" of "networkPrediction.newSession" is an integer from 1 to 255.', function() open({commandSize = 0}) end)
    Tests.refuses('names "boat", which is no type of the option "types".', function() open({predicted = {'boat'}}) end)
    Tests.refuses('gives "runner.color" a value', function() open({tolerances = {runner = {color = 1}}}) end)
    Tests.refuses('The option "snapshots" of "networkPrediction.newSession" is an object of "snapshots.newSnapshots", not a table.', function() open({snapshots = {}}) end)
    Tests.refuses('Unknown option "speed".', function() open({speed = 1}) end)
    Tests.refuses('The option "migration" belongs to', function() open({migration = true}) end)
    Tests.refuses('is a string of at most 1 bytes', function() match.server.session:update(0, 'long') end)
    Tests.refuses('The match has no object 99 to bind.', function() match.server.session:bind(99, {}) end)
    Tests.refuses('has no field "color"', function() match.server.session:bind(match.ball, {}, {'color'}) end)
end)

function Tests.main()
    local failures = 0
    for _, case in ipairs(Tests.cases) do
        local passed, message = xpcall(case.run, debug.traceback)
        if passed then
            print('Passed: ' .. case.name .. '.')
        else
            failures = failures + 1
            print('Failed: ' .. case.name .. '. ' .. tostring(message))
        end
    end
    print(string.format('%d of %d tests of the Network Prediction plugin passed.', #Tests.cases - failures, #Tests.cases))
    haylen.quit({status = failures == 0 and 0 or 1})
end

Tests.main()
