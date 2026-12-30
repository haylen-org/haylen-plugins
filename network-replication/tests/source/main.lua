-- The tests of the Network Replication plugin, which "haylen app build tests --target player" builds and the headless player runs. Each test plays a match of several players in this app over the local network of the engine, and the app quits with the status 1 when a test fails.
local haylen = require('haylen')
local networkReplication = require('network-replication')
local Cable = require('cable')
local Match = require('match')

local Tests = {}

Tests.cases = {}
Tests.kBadNetwork = {latency = 0.08, jitter = 0.03, loss = 0.2}

function Tests.add(name, run)
    Tests.cases[#Tests.cases + 1] = {name = name, run = run}
end

-- The options of a match over a network with latency, jitter and loss.
function Tests.bad(options)
    for key, value in pairs(Tests.kBadNetwork) do
        options[key] = value
    end
    return options
end

-- Checks that a call raises an error whose text holds the sentence.
function Tests.refuses(sentence, run)
    local passed, message = pcall(run)
    assert(not passed, 'Nothing refused the call that should say: ' .. sentence)
    assert(string.find(tostring(message), sentence, 1, true), 'The error is "' .. tostring(message) .. '" instead of "' .. sentence .. '".')
end

Tests.add('Every player shows the state of the authority through latency, jitter and loss', function()
    local match = Match.new(Tests.bad({players = 3, seed = 5}))
    for index = 1, 12 do
        match:addUnit({pace = index})
    end
    match:start()
    match:play(300)
    match.units[3].health = 40
    match:removeUnit(match.units[5])
    match:play(120)
    match:checkAgreement()
    for index = 2, 4 do
        local heard = match.players[index].heard
        assert(#heard.created == 12 and #heard.removed == 1, 'The player ' .. index .. ' heard ' .. #heard.created .. ' objects come and ' .. #heard.removed .. ' leave.')
        assert(#heard.changed == 1 and heard.changed[1].object == 3, 'The player ' .. index .. ' did not hear one change of the health of the object 3.')
    end
end)

Tests.add('A player that joins in the middle of the match gets its data and every object', function()
    local match = Match.new({players = 1, latency = 0.04, accept = function(player, data) return {data = {map = 'harbor', name = data and data.name, player = player}} end})
    for _ = 1, 5 do
        match:addUnit({pace = 2})
    end
    match:start()
    match:play(200)
    local late = match:addPlayer({data = {name = 'Ada'}})
    match:start()
    local welcome = late.heard.started[1].data
    assert(welcome.map == 'harbor' and welcome.name == 'Ada' and welcome.player == 3, 'The authority did not answer the data of the player.')
    assert(match.host.heard.joined[2].player == 3 and match.host.heard.joined[2].data.name == 'Ada', 'The authority did not hear the data of the player that joined.')
    match:checkAgreement()
end)

Tests.add('The fields of an owner reach the authority and the other players', function()
    local match = Match.new(Tests.bad({players = 1, seed = 9}))
    local other = match:addPlayer({})
    match:start()
    local unit = match:addUnit({owner = 2})
    local owner = match.players[2]
    match:waitFor('the owner shows its unit', function() return owner.shown[unit.object] end)
    owner.shown[unit.object].aim = 321
    match:waitFor('the authority holds the aim', function() return unit.aim == 321 end)
    match:waitFor('the other player shows the aim', function() return other.shown[unit.object] and other.shown[unit.object].aim == 321 end)
end)

Tests.add('The function of the steps of a player runs once for each step in order', function()
    local steps = {}
    local match = Match.new({players = 0, latency = 0.05, jitter = 0.02})
    match:addPlayer({step = function(step) steps[#steps + 1] = step end})
    match:start()
    match:play(200)
    assert(#steps > 150, 'The player ran only ' .. #steps .. ' steps.')
    for index = 2, #steps do
        assert(steps[index] == steps[index - 1] + 1, 'The step ' .. steps[index] .. ' followed the step ' .. steps[index - 1] .. '.')
    end
end)

Tests.add('The time that a player shows runs forward at an even pace behind the authority', function()
    local match = Match.new(Tests.bad({players = 1, seed = 13}))
    match:start()
    match:play(60)
    local session = match.players[2].session
    local before = session.viewStep
    for _ = 1, 600 do
        match:play(1)
        local moved = session.viewStep - before
        assert(moved > 0.8 and moved < 1.2, 'The view moved by ' .. moved .. ' steps in a frame of one step.')
        before = session.viewStep
    end
    local behind = match.host.session.step - session.viewStep
    assert(behind > 5 and behind < 30, 'The player shows the state ' .. behind .. ' steps behind the authority.')
end)

Tests.add('Reliable calls arrive once and in order through loss, and each one with the state of its step', function()
    local match = Match.new(Tests.bad({players = 2, seed = 21}))
    match:start()
    for index = 1, 40 do
        local unit = match:addUnit()
        unit.health = index
        match.host.session:call('explode', {object = unit.object, arguments = index})
        match:play(3)
    end
    match:play(240)
    for index = 1, 3 do
        local values = Match.arguments(match.players[index], 'explode')
        assert(#values == 40, 'The player ' .. index .. ' heard ' .. #values .. ' of 40 calls.')
        for place, value in ipairs(values) do
            assert(value == place, 'The player ' .. index .. ' heard the call ' .. value .. ' at the place ' .. place .. '.')
        end
    end
    for _, call in ipairs(match.players[2].calls) do
        assert(call.shown and call.shown.health == call.arguments, 'A call arrived before the state of its object.')
        assert(call.viewStep >= call.step, 'A call of the step ' .. call.step .. ' ran while the player showed the step ' .. call.viewStep .. '.')
    end
end)

Tests.add('A call reaches the players that have an object which leaves right after it', function()
    local match = Match.new({players = 1, latency = 0.05})
    match:start()
    local unit = match:addUnit()
    match:play(60)
    match.host.session:call('explode', {object = unit.object, arguments = 'last'})
    match:removeUnit(unit)
    match:play(60)
    local player = match.players[2]
    assert(#Match.arguments(player, 'explode') == 1, 'The player did not hear the call.')
    assert(player.calls[1].shown, 'The object left before the call showed.')
    assert(#player.heard.removed == 1, 'The object did not leave.')
end)

Tests.add('A call about an object reaches only the players that receive the object', function()
    local match = Match.new({players = 2, latency = 0.02, accept = function(player) return {groups = 1 << (player - 2)} end})
    match:start()
    local unit = match:addUnit({groups = 1})
    match.host.session:call('explode', {object = unit.object})
    match.host.session:call('spark', {player = 3, arguments = {7, 8}})
    match:play(90)
    assert(#match.players[2].calls == 1 and match.players[2].calls[1].name == 'explode', 'The player 2 did not hear the call about its object.')
    assert(#match.players[3].calls == 1 and match.players[3].calls[1].arguments[2] == 8, 'The player 3 heard a call about an object that it does not receive, or not its own.')
    assert(#match.host.calls == 1, 'The authority heard a call that goes to one player.')
end)

Tests.add('Only the owner of an object makes its calls, and the authority hears the step that the owner saw', function()
    local match = Match.new({players = 2, latency = 0.05})
    match:start()
    local unit = match:addUnit({owner = 2, pace = 1})
    match:play(60)
    local owner = match.players[2]
    local seen = owner.shown[unit.object].x
    owner.session:call('fire', {object = unit.object, arguments = seen})
    match:play(30)
    local call = match.host.calls[1]
    assert(call and call.name == 'fire' and call.player == 2 and call.object == unit.object, 'The authority did not hear the call of the owner.')
    assert(math.abs(match.host.session.replicator:valueAt(unit.object, 'x', call.step) - seen) < 0.05, 'The state of the step of the call is not the one that the owner saw.')

    Tests.refuses('belongs to the owner of the object', function() match.players[3].session:call('fire', {object = unit.object}) end)
    Tests.refuses('belongs to the authority of the match', function() owner.session:call('explode') end)
    Tests.refuses('needs the option "object"', function() owner.session:call('fire') end)
    Tests.refuses('The match has no object 99', function() owner.session:call('cheer', {object = 99}) end)
    Tests.refuses('has no call "dance"', function() owner.session:call('dance') end)

    owner.session:call('fire', {object = unit.object})
    match.host.session.replicator:setOwner(unit.object, 3)
    match:play(30)
    assert(#match.host.calls == 1, 'The authority heard a call of a player that owns the object no more.')
    match.players[3].session:call('cheer', {arguments = 'Hooray'})
    match:play(30)
    assert(match.host.calls[2].player == 3 and match.host.calls[2].arguments == 'Hooray', 'The authority did not hear the call of anyone.')
end)

Tests.add('The authority refuses a player that does not fit and says why', function()
    local match = Match.new({players = 0, latency = 0.02, accept = function(_, data) return data ~= 'late', 'The match is full.' end})
    local cases = {
        {reason = 'types', options = {types = {{name = 'unit', fields = {{name = 'x'}}}}}},
        {reason = 'options', options = {sendInterval = 5}},
        {reason = 'calls', options = {calls = {{name = 'explode'}}}},
        {reason = 'refused', options = {data = 'late'}},
    }
    for index, case in ipairs(cases) do
        local player = match:addPlayer(case.options)
        match:play(60)
        local ending = player.heard.ended[1]
        assert(ending and ending.reason == case.reason, 'The player ended with the reason "' .. tostring(ending and ending.reason) .. '" instead of "' .. case.reason .. '".')
        assert(match.host.heard.refused[index].reason == case.reason, 'The authority did not tell the refusal "' .. case.reason .. '".')
    end
    assert(match.players[5].heard.ended[1].message == 'The match is full.', 'The player did not hear the sentence of the app.')
    assert(#match.host.session:players() == 0, 'A refused player is in the match.')
end)

Tests.add('A player of another version of the plugin ends with the reason', function()
    local match = Match.new({players = 0})
    local peer = match.network:addPeer('client')
    peer:send(1, 'HRP' .. string.char(200, 1, 0, 0), {channel = 'reliableOrdered'})
    match:play(5)
    assert(match.host.heard.refused[1].reason == 'version', 'The authority took a player of another version.')
    match.host.peer:send(2, 'Hello.')
    local player = {peer = peer}
    match.players[2] = player
    match:open(player, {players = {1}})
    match:play(5)
    match.host.peer:send(2, 'HRP' .. string.char(200, 1, 0, 0), {channel = 'reliableOrdered'})
    match:play(5)
    assert(player.heard.message[1].data == 'Hello.', 'The session did not hand over a message of the app.')
    assert(player.heard.ended[1].reason == 'version', 'The player went on with an authority of another version.')
end)

Tests.add('Players leave, freeze and are disconnected, and the match goes on', function()
    local match = Match.new({players = 4, latency = 0.02, timeout = 2, returnTime = 1})
    match:start()
    local unit = match:addUnit({owner = 2, pace = 1})
    match:play(30)

    match.players[2].peer:close()
    match.frozen[2] = true
    match:play(30)
    local left = match.host.heard.left
    assert(left[1].player == 2 and left[1].reason == 'left', 'The authority did not hear the player 2 leave.')
    assert(match.host.session.replicator:owner(unit.object) == nil, 'The object kept its owner.')

    match.frozen[3] = true
    match:play(210)
    assert(left[2].player == 3 and left[2].reason == 'timeout', 'The authority kept a silent player.')
    match.frozen[3] = nil
    match:play(5)
    assert(match.players[3].heard.ended[1].reason == 'left', 'The silent player did not hear that it is out.')

    match.host.session:disconnect(4)
    match:play(30)
    assert(left[3].player == 4 and left[3].reason == 'disconnected', 'The authority kept the player that it disconnected.')
    assert(match.players[4].heard.ended[1].reason == 'left', 'The disconnected player did not hear it.')
    local players = match.host.session:players()
    assert(#players == 1 and players[1] == 5, 'The match does not go on with the player 5 alone.')

    match.frozen[1] = true
    match:play(390)
    assert(match.players[5].heard.ended[1].reason == 'timeout', 'The player went on with a silent authority.')
end)

Tests.add('A player that lost the connection comes back to its place and its objects', function()
    local match = Match.new({players = 2, latency = 0.03, jitter = 0.01, seed = 6})
    match:start()
    local own, other, gone = match:addUnit({owner = 2, pace = 1}), match:addUnit({pace = 2}), match:addUnit()
    match:play(120)
    local lost = match.players[2]
    lost.shown[own.object].aim = 12
    match:play(60)

    Cable.lose(match.cables, 2)
    match:play(10)
    match.host.session:call('explode', {object = own.object})
    match:play(900)
    local host = match.host
    assert(#host.heard.away == 1 and host.heard.away[1].player == 2 and host.heard.away[1].returnTime == 60, 'The authority did not hear that the match waits for the player 2.')
    assert(lost.heard.away[1].player == 1 and lost.session.state == 'running' and lost.session:awayPlayers()[1] == 1, 'The player does not wait for the authority.')
    assert(host.session:awayPlayers()[1] == 2 and #host.session:players() == 2, 'The player that is away lost its place.')
    assert(host.session.replicator:owner(own.object) == 2 and own.aim == 12, 'The object of the player that is away lost its owner or what it wrote.')
    match:removeUnit(gone)
    local added = match:addUnit({pace = 1})
    other.health = 30

    Cable.bring(match.cables, 2, true)
    match:play(120)
    assert(#host.heard.returned == 1 and host.heard.returned[1].player == 2 and #lost.heard.returned == 1, 'The two sides did not hear that the player is back.')
    assert(#host.session:awayPlayers() == 0 and #lost.session:awayPlayers() == 0, 'The match still waits for a player that is back.')
    assert(#host.heard.joined == 2 and #host.heard.left == 0 and #lost.heard.ended == 0, 'The player joined the match again instead of going on.')
    assert(lost.shown[added.object] and not lost.shown[gone.object], 'The player does not show what came and went meanwhile.')
    lost.shown[own.object].aim = 34
    match:play(60)
    assert(own.aim == 34, 'The authority does not hear what the player writes since it is back.')
    match:checkAgreement()
end)

Tests.add('A player that loses the connection while it joins asks again', function()
    local match = Match.new({players = 1, latency = 0.1})
    match:addUnit({pace = 1})
    match:waitFor('the authority welcomes the player', function() return #match.host.heard.joined == 1 end)
    assert(match.players[2].session.side.playerNumber == nil, 'The welcome of the player arrived already, so the test loses nothing.')
    Cable.lose(match.cables, 2)
    match:play(60)
    Cable.bring(match.cables, 2, true)
    match:start()
    match:checkAgreement()
end)

Tests.add('A player whose time to come back ran out leaves, and its late return changes nothing', function()
    local match = Match.new({players = 2, latency = 0.02, returnTime = 3})
    match:start()
    local unit = match:addUnit({owner = 2})
    match:play(60)
    Cable.lose(match.cables, 2)
    match:play(170)
    assert(#match.host.heard.left == 0, 'The match gave the player up before its time ran out.')
    match:play(30)
    local left = match.host.heard.left
    assert(#left == 1 and left[1].player == 2 and left[1].reason == 'timeout' and left[1].message == 'The player 2 did not come back within 3 seconds.', 'The authority did not hear that the time of the player ran out.')
    assert(match.host.session.replicator:owner(unit.object) == nil and match.players[2].heard.ended[1].reason == 'timeout', 'The object kept its owner, or the player still waits.')
    Cable.bring(match.cables, 2, true)
    match:play(30)
    assert(#match.host.session:players() == 1 and #match.host.heard.joined == 2, 'The player came back after its time.')
    match:play(60)
    assert(match.players[3].session.state == 'running', 'The match does not go on with the player 3.')
end)

Tests.add('A player that is gone for good or comes back as a new one leaves at once', function()
    for _, act in ipairs({Cable.forget, function(cables, player) Cable.bring(cables, player, false) end}) do
        local match = Match.new({players = 1, latency = 0.02})
        match:start()
        match:play(30)
        Cable.lose(match.cables, 2)
        match:play(60)
        act(match.cables, 2)
        match:play(5)
        assert(match.host.heard.left[1].reason == 'left' and match.players[2].heard.ended[1].reason == 'left', 'A side of the match still waits.')
    end
end)

Tests.add('A match that waits for nobody lets a player go with its connection', function()
    local match = Match.new({players = 1, latency = 0.02, returnTime = 0})
    match:start()
    Cable.lose(match.cables, 2)
    match:play(5)
    assert(match.host.heard.left[1].reason == 'left' and match.players[2].heard.ended[1].reason == 'left' and #match.host.heard.away == 0, 'The match waited although "returnTime" is 0.')
end)

Tests.add('A silent player comes back to its place', function()
    local match = Match.new({players = 1, latency = 0.03, timeout = 1})
    match:start()
    local unit = match:addUnit({owner = 2, pace = 1})
    match:play(60)
    match.frozen[2] = true
    match:play(900)
    assert(match.host.session:awayPlayers()[1] == 2, 'The authority does not wait for the silent player.')
    match.frozen[2] = nil
    match:play(120)
    assert(#match.host.heard.returned == 1 and match.host.session.replicator:owner(unit.object) == 2, 'The silent player did not come back to its object.')
    match:checkAgreement()
end)

Tests.add('Two members with a next host wait for each other, and the one that stays goes on alone', function()
    local match = Match.new({players = 1, members = true, migration = true, latency = 0.02, returnTime = 5})
    match:start()
    match:addUnit({pace = 1})
    match:play(60)
    local other = match.players[2]
    Cable.lose(match.cables, 1)
    match:play(120)
    assert(not other.session.isAuthority and other.session:awayPlayers()[1] == 1, 'The player took the match over instead of waiting for its host.')
    Cable.bring(match.cables, 1, true)
    match:play(120)
    match:checkAgreement()

    Cable.lose(match.cables, 1)
    match:waitFor('the player goes on without the host', function() return other.session.isAuthority end, 330)
    assert(other.heard.migrated[1].earlier == 1 and other.heard.left[1].reason == 'timeout', 'The next host did not hear why it decides the match.')
end)

Tests.add('A match with another member goes on at once without a host that lost its connection', function()
    local match = Match.new({players = 2, members = true, migration = true, latency = 0.02})
    match:start()
    match:play(60)
    Cable.lose(match.cables, 1)
    match:play(60)
    local second, third = match.players[2], match.players[3]
    assert(second.session.authority == third.session.authority and second.session.authority ~= 1, 'The members did not agree on the next host.')
    assert(second.session.state == 'running' and third.session.state == 'running', 'The match of a member ended.')
end)

Tests.add('A player with damaged packets leaves the match', function()
    local match = Match.new({players = 2})
    match:start()
    local number = match.players[2].session.side.playerNumber
    match.players[2].peer:send(1, string.pack('<c3BBI2', 'HRP', 2, 7, number) .. 'xx')
    match.players[3].peer:send(1, string.pack('<c3BBI2', 'HRP', 2, 7, number + 40) .. 'xx')
    match:play(5)
    assert(#match.host.heard.left == 1 and match.host.heard.left[1].player == 2 and match.host.heard.left[1].reason == 'invalidPacket', 'The authority kept the player of a damaged packet.')
    assert(#match.host.session:players() == 1, 'A late packet of an earlier session took a player out.')
end)

Tests.add('A new session of a player on the same peer takes the place of its old one', function()
    local match = Match.new({players = 1, latency = 0.03})
    match:addUnit({pace = 1})
    match:start()
    match:play(60)
    local player = match.players[2]
    player.session:close()
    match:open(player, {players = {1}})
    match:start()
    assert(#match.host.heard.joined == 2 and match.host.heard.left[1].reason == 'left', 'The authority did not take the new session of the player.')
    match:checkAgreement()
end)

Tests.add('A member of a match between peers decides the state', function()
    local match = Match.new(Tests.bad({players = 2, members = true, seed = 4}))
    for _ = 1, 4 do
        match:addUnit({pace = 3})
    end
    match:start()
    match:play(120)
    match:checkAgreement()
    local stray = match:addPlayer({authority = 2})
    match:waitFor('the member hears that it follows the wrong one', function() return stray.heard.ended[1] end)
    assert(stray.heard.ended[1].reason == 'authority', 'The member followed another member.')
end)

Tests.add('The match goes on with another player after its host left', function()
    local match = Match.new(Tests.bad({players = 3, members = true, migration = true, seed = 17}))
    match:start()
    -- The players go on as the authority in the order in which they joined, which the network decides.
    local order = match.host.session:players()
    local host, owner, other = match.players[order[1]], match.players[order[2]], match.players[order[3]]
    local own = match:addUnit({owner = 1, pace = 2})
    local ship = match:addUnit({owner = order[2]})
    match:addUnit({pace = 1})
    match:play(120)
    owner.shown[ship.object].aim = 77
    match:play(60)
    local before = host.shown[own.object].x

    match.host.session:close()
    match.host.peer:close()
    match:waitFor('another player decides the match', function() return host.session.isAuthority end)
    assert(host.heard.migrated[1].earlier == 1 and host.heard.left[1].player == 1, 'The next authority did not hear of the change.')
    host.shown[ship.object].health = 60
    local added = host.session.replicator:addObject('unit')
    host.shown[added] = {x = 5, health = 90, aim = 0}
    host.session.replicator:bind(added, host.shown[added])
    match:waitFor('the others go on with it', function() return #owner.heard.migrated == 1 and #other.heard.migrated == 1 end)
    match:play(120)

    assert(#host.heard.joined == 0 and #host.heard.left == 1, 'The players of the match joined it or left it again.')
    assert(#host.session:players() == 2, 'The next authority plays with ' .. #host.session:players() .. ' players.')
    assert(host.shown[own.object].x >= before and host.session.replicator:owner(own.object) == nil, 'The object of the host did not go on.')
    assert(host.session.replicator:owner(ship.object) == order[2] and host.shown[ship.object].aim == 77, 'The object of a player lost its owner or what it wrote.')
    for index, player in ipairs({owner, other}) do
        assert(player.session.state == 'running' and #player.heard.removed == 0, 'The player ' .. order[index + 1] .. ' lost the match or an object.')
        for object, unit in pairs(host.shown) do
            local shown = player.shown[object]
            assert(shown and math.abs(shown.x - unit.x) < 0.02 and shown.health == unit.health, 'The player ' .. order[index + 1] .. ' shows another state of the object ' .. object .. '.')
        end
    end

    -- A player that comes later names any player of the match and is sent on to the one that decides it.
    local late = match:addPlayer({authority = order[3]})
    match:waitFor('the late player runs', function() return late.session.state == 'running' end)
    assert(late.session.authority == order[1] and #host.heard.joined == 1, 'The late player did not reach the next authority.')
end)

Tests.add('A player that alone lost the host ends its match, and the others stay', function()
    local match = Match.new({players = 3, members = true, migration = true})
    match:start()
    match:addUnit({pace = 1})
    match:play(60)
    local order = match.host.session:players()
    match.host.session:disconnect(order[1])
    match:play(400)
    local ended = match.players[order[1]].heard.ended[1]
    assert(ended and ended.reason == 'left', 'The player that lost the host still plays.')
    assert(match.players[order[2]].session.authority == 1 and match.players[order[3]].session.authority == 1 and #match.host.session:players() == 2, 'The others did not stay with the host.')
end)

Tests.add('The match goes on with the player that the function of the app names', function()
    local owner = 1
    local match = Match.new({players = 3, members = true, migration = function() return owner end})
    match:start()
    match:addUnit({pace = 1})
    match:play(60)
    local order = match.host.session:players()
    local alone, other, named = match.players[order[1]], match.players[order[2]], match.players[order[3]]

    -- The player that alone lost the host waits for another name and ends its match without one.
    match.host.session:disconnect(order[1])
    match:play(60)
    assert(alone.session.isMigrating and alone.session.state == 'running', 'The player that lost the host did not wait for the next one.')
    match:waitFor('the player that alone lost the host ends its match', function() return alone.heard.ended[1] end)

    match.host.session:close()
    match.host.peer:close()
    match:play(60)
    assert(other.session.isMigrating and named.session.isMigrating, 'A player went on before the app named the next host.')
    owner = order[3]
    match:waitFor('the match goes on with the named player', function() return #other.heard.migrated == 1 end)
    assert(named.session.isAuthority and other.session.authority == order[3], 'Another player decides the match.')
end)

Tests.add('The options of a session are checked with sentences that name them', function()
    local match = Match.new({players = 0})
    local peer = match.network:addPeer('client')
    local open = networkReplication.newSession
    Tests.refuses('main.lua', function() open({peer = peer, types = Match.kTypes, speed = 2}) end)
    Tests.refuses('Unknown option "speed".', function() open({peer = peer, types = Match.kTypes, speed = 2}) end)
    Tests.refuses('main.lua', function() open({peer = peer, types = Match.kTypes, sendInterval = 0}) end)
    Tests.refuses('The option "sendInterval" of "networkReplication.newSession" is an integer from 1 to 10.', function() open({peer = peer, types = Match.kTypes, sendInterval = 0}) end)
    Tests.refuses('that no other call has', function() open({peer = peer, types = Match.kTypes, calls = {{name = 'a'}, {name = 'a'}}}) end)
    Tests.refuses('Raise the option "history"', function() open({peer = peer, types = Match.kTypes, maxViewDelay = 64}) end)
    Tests.refuses('has no event "dance"', function() match.host.session:on('dance', print) end)
    Tests.refuses('main.lua', function() match.host.session:on('dance', print) end)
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
    print(string.format('%d of %d tests of the Network Replication plugin passed.', #Tests.cases - failures, #Tests.cases))
    haylen.quit({status = failures == 0 and 0 or 1})
end

Tests.main()
