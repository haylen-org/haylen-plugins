-- The tests of the matchmaking and the measures of a client, which need the server of the transport `ws`, whose addresses need no certificate.
local colyseus = require('colyseus')
local Check = require('check')

local ClientTests = {}

ClientTests.cases = {}

-- An address of this device on a port that nothing listens on.
ClientTests.kClosedAddress = '127.0.0.1:1'

function ClientTests.add(name, run)
    ClientTests.cases[#ClientTests.cases + 1] = {name = name, run = run}
end

ClientTests.add('A client creates a room that another client joins by its name and by its ID', function(client)
    local key = 'pair' .. tostring(math.random(1, 1000000000))
    local first = Check.value(client:create('test', {key = key, name = 'ana'}), 'The creation')
    local second = Check.value(client:join('test', {key = key, name = 'bia'}), 'The join')
    local third = Check.value(client:joinById(first.roomId, {name = 'caio'}), 'The join by ID')
    Check.equal(second.roomId, first.roomId, 'The room of the join')
    Check.equal(third.roomId, first.roomId, 'The room of the join by ID')
    Check.wait(function()
        return first.state and first.state.stage == 1 and first.state.players.size == 3
    end, 'The three players')
    Check.equal(first.state.players:get(second.sessionId), 'bia', 'The name of the second player')
    for _, room in ipairs({first, second, third}) do
        room:leave():await()
    end
end)

ClientTests.add('The token of the authentication reaches the room', function(client)
    client.auth.token = 'secret'
    local room = Check.value(client:create('test'), 'The creation')
    Check.wait(function()
        return room.state and room.state.stage == 1 and room.state.players:has(room.sessionId)
    end, 'The player')
    Check.equal(room.state.players:get(room.sessionId), 'secret', 'The token that the room read')
    client.auth.token = nil
    room:leave():await()
end)

ClientTests.add('The server refuses a client and a room that does not exist', function(client)
    Check.failure(client:joinOrCreate('test', {refuse = true}), 'server', 'The refused join')
    Check.failure(client:joinOrCreate('nowhere'), 'server', 'The join of an unknown room')
    Check.failure(client:joinById('nowhere'), 'server', 'The join of an unknown ID')
end)

ClientTests.add('A connection that fails names its code to the join and to the measure of the latency', function(client)
    local seat = {name = 'test', roomId = 'nowhere', sessionId = 'nobody', publicAddress = ClientTests.kClosedAddress}
    local join = Check.failure(client:consumeSeatReservation(seat), 'connection', 'The join of a server that does not listen')
    Check.equal(join.data.code, 'failed', 'The code of the connection of the join')
    local unreachable = colyseus.Client.new('ws://' .. ClientTests.kClosedAddress)
    local measure = Check.failure(unreachable:getLatency({timeout = 5000}), 'connection', 'The latency of a server that does not listen')
    Check.equal(measure.data.code, 'failed', 'The code of the connection of the measure')
end)

ClientTests.add('A client takes its seat back with the token of a room', function(client)
    local room = Check.value(client:create('test', {name = 'ana'}), 'The creation')
    room.reconnection.enabled = false
    local token, sessionId = room.reconnectionToken, room.sessionId
    room:leave(false):await()
    local again = Check.value(client:reconnect(token), 'The reconnection')
    Check.equal(again.sessionId, sessionId, 'The session after the reconnection')
    Check.wait(function()
        return again.state and again.state.stage == 1
    end, 'The state after the reconnection')
    again:leave():await()
end)

ClientTests.add('A client measures its latency', function(client)
    Check.that(Check.value(client:getLatency({pingCount = 3}), 'The latency') >= 0, 'The latency is negative.')
end)

return ClientTests
