-- The tests of a room of the test server of the folder `server`, which run over each transport.
local colyseus = require('colyseus')
local net = require('haylen.net')
local Check = require('check')

local RoomTests = {}

RoomTests.cases = {}

-- The seconds that a reconnection lasts at most. A server of the transport `h3` gives the seat of a connection that it closed back only once its session ended, some seconds later.
RoomTests.kReconnectionBound = 20

function RoomTests.add(name, run)
    RoomTests.cases[#RoomTests.cases + 1] = {name = name, run = run}
end

RoomTests.add('A join delivers the whole state', function(join)
    local room = join()
    local state = Check.wait(function()
        return room.state and room.state.stage == 1 and room.state
    end, 'The state')
    Check.equal(state.text, 'olá, 世界', 'The text')
    Check.equal(state.flag, true, 'The flag')
    Check.equal(state.number, 1.5, 'The number')
    local integers = {int8 = -128, uint8 = 255, int16 = -32768, uint16 = 65535, int32 = -2147483648, uint32 = 4294967295, int64 = -9007199254740991, uint64 = 9007199254740991, bigint64 = math.mininteger, biguint64 = math.maxinteger}
    for name, value in pairs(integers) do
        Check.equal(state[name], value, string.format('The field "%s"', name))
    end
    Check.equal(state.float32, 0.25, 'The field "float32"')
    Check.equal(state.float64, 0.1, 'The field "float64"')
    Check.that(math.abs(state.heading - 1) < 0.0001, 'The heading is no 1.')
    Check.equal(state.origin.y, -4.5, 'The origin')
    Check.equal(state.items.size, 2, 'The size of the items')
    Check.equal(state.items:get('sword').at.y, 20.0, 'The place of the sword')
    Check.equal(#state.line, 3, 'The length of the line')
    Check.equal(state.line[3].name, 'Third', 'The last of the line')
    Check.list(state.scores, {5, -7, 300000}, 'the scores')
    Check.that(state.tags:has('red') and state.tags:has('fast'), 'The tags lack one of theirs.')
    Check.that(state.log:has('start'), 'The log lacks its first line.')
    Check.that(state.players:has(room.sessionId), 'The state lacks the player of this client.')
end)

RoomTests.add('A patch changes the state and calls the listeners of its changes', function(join)
    local room = join()
    Check.wait(function()
        return room.state and room.state.stage == 1
    end, 'The state')
    local callbacks = colyseus.Callbacks.get(room)
    local heard = {}
    callbacks:listen('text', function(value, previous)
        heard.text = previous .. ' > ' .. value
    end, false)
    callbacks:onAdd('items', function(item, key)
        heard.added = key .. ' ' .. item.name
    end, false)
    callbacks:onRemove('items', function(item, key)
        heard.removed = key .. ' ' .. item.name
    end)
    room:send('change')
    local state = room.state
    Check.wait(function()
        return state.stage == 2
    end, 'The change')
    Check.equal(heard.text, 'olá, 世界 > changed', 'What the listener of the text heard')
    Check.equal(heard.added, 'bow Bow', 'What the listener of the added items heard')
    Check.equal(heard.removed, 'sword Sword', 'What the listener of the removed items heard')
    Check.equal(state.number, -200, 'The number')
    Check.that(math.abs(state.heading + 1) < 0.0001, 'The heading is no -1.')
    Check.equal(state.origin.y, 8.5, 'The new origin')
    Check.equal(state.items:get('arrow').count, 29, 'The count of the arrows')
    local names = {}
    for _, item in state.line:entries() do
        names[#names + 1] = item.name
    end
    Check.list(names, {'First', 'Third', 'Fourth'}, 'the names of the line')
    Check.list(state.scores, {9, 5, -7, 300000}, 'the scores')
    Check.that(not state.tags:has('red') and state.tags:has('calm'), 'The tags did not change.')
    Check.equal(state.log.size, 2, 'The size of the log')

    room:send('clear')
    Check.wait(function()
        return state.stage == 3
    end, 'The cleared state')
    Check.equal(state.items.size + #state.line + #state.scores + state.tags.size + state.log.size, 0, 'The count of the items')
end)

RoomTests.add('A field that may be lost keeps its newest value', function(join, transport)
    -- A server of the transport `ws` never sends the changes of such a field.
    if transport ~= 'h3' then
        return
    end
    local room = join()
    local first = Check.wait(function()
        return room.state and room.state.beat
    end, 'The first beat')
    Check.wait(function()
        return room.state.beat > first + 3
    end, 'A later beat')
end)

RoomTests.add('Messages travel in both directions with every kind of value', function(join)
    local room = join()
    local echo = Check.messages(room, 'echo')
    room:send('echo', {text = 'olá, 世界', list = {1, 2, 3}, deep = {on = true, half = 0.5}, small = -7, large = 5000000000})
    local answer = echo()
    Check.equal(answer.text, 'olá, 世界', 'The text')
    Check.list(answer.list, {1, 2, 3}, 'the list')
    Check.equal(answer.deep.half, 0.5, 'The half')
    Check.equal(answer.small, -7, 'The small number')
    Check.equal(math.tointeger(answer.large), 5000000000, 'The large number')
    local long = string.rep('haylen ', 20000)
    room:send('echo', long)
    Check.equal(echo(), long, 'A long text')

    local nothing = Check.messages(room, 'nothing')
    room:send('nothing')
    Check.equal(nothing().arrived, true, 'What a message without a payload gave the server')
    local undefined = Check.messages(room, 'undefined')
    room:send('undefined')
    Check.equal(undefined().missing, nil, 'An "undefined"')
    local numbered = Check.messages(room, 8)
    room:send(7, 'seven')
    Check.equal(numbered(), 'seven', 'The payload of a type with a number')
    local bytes = Check.messages(room, 'bytes')
    room:sendBytes('bytes', '\0\1\254\255')
    Check.equal(bytes(), '\0\1\254\255', 'The bytes')
    room:sendUnreliable('echo', 'light')
    Check.equal(echo(), 'light', 'A message that may be lost')
end)

RoomTests.add('A date crosses as an instant in both directions', function(join)
    local room = join()
    local dates = Check.messages(room, 'date')
    room:send('date', {at = net.messagePackTimestamp(1600000000, 456000000)})
    local answer = dates()
    Check.equal(math.tointeger(answer.read), 1600000000456, 'The date that the server read')
    Check.equal(answer.at.seconds, 1700000000, 'The seconds of the date')
    Check.equal(answer.at.nanoseconds, 123000000, 'The nanoseconds of the date')
end)

RoomTests.add('A request answers, is refused, fails and runs out of time', function(join)
    local room = join()
    Check.equal(Check.value(room:request('add', {a = 2, b = 3}), 'The request "add"'), 5, 'The sum')
    Check.equal(Check.value(room:request('add', {a = 1, b = 1}, {mode = 'unreliable'}), 'The unreliable request'), 2, 'The unreliable sum')
    Check.equal(Check.failure(room:request('refuse'), 'rejected', 'The request "refuse"').data.reason, 'full', 'The reason of the server')
    Check.failure(room:request('fail'), 'server', 'The request "fail"')
    Check.failure(room:request('silent', nil, {timeout = 200}), 'timeout', 'The request "silent"')
end)

RoomTests.add('The inputs of both modes reach the server in order', function(join)
    for _, mode in ipairs({'reliable', 'unreliable'}) do
        local room = join()
        local inputs = Check.messages(room, 'input')
        local input = room:input({mode = mode})
        for step = 1, 3 do
            input.data.step = step
            input.data.x = step / 2
            input.data.jump = step == 2
            input:send()
        end
        for step = 1, 3 do
            local taken = inputs()
            Check.equal(taken.step, step, 'The step of the mode ' .. mode)
            Check.equal(taken.jump, step == 2, 'The jump of the mode ' .. mode)
        end
        Check.wait(function()
            return input.lastProcessed == 3
        end, 'The acknowledgement of the mode ' .. mode)
        room:leave():await()
    end
end)

RoomTests.add('A ping measures and a fault of the server reaches the room', function(join)
    local room = join()
    local measured
    room:ping(function(milliseconds)
        measured = milliseconds
    end)
    Check.that(Check.wait(function()
        return measured
    end, 'The ping') >= 0, 'The ping is negative.')
    local fault
    room:onError(function(code, message)
        fault = {code = code, message = message}
    end)
    room:send('fault')
    Check.wait(function()
        return fault
    end, 'The fault')
    Check.equal(fault.code, 999, 'The code of the fault')
    Check.equal(fault.message, 'A fault of the test.', 'The message of the fault')
end)

RoomTests.add('A connection that drops comes back with its state and the messages that waited', function(join)
    local room = join()
    room.reconnection.minUptime = 0
    local echo = Check.messages(room, 'echo')
    local dropped, back = nil, false
    room:onDrop(function(code)
        dropped = code
        room:send('echo', 'waited')
    end)
    room:onReconnect(function()
        back = true
    end)
    local token = room.reconnectionToken
    room:send('drop')
    Check.wait(function()
        return dropped
    end, 'The drop')
    Check.equal(dropped, 4010, 'The code of the drop')
    Check.wait(function()
        return back
    end, 'The reconnection', RoomTests.kReconnectionBound)
    Check.that(room.reconnectionToken ~= token, 'The server gave no new token.')
    Check.equal(echo(), 'waited', 'The message that waited')
    Check.equal(room.state.items.size, 2, 'The size of the items after the reconnection')

    dropped, back = nil, false
    room:leave(false)
    Check.wait(function()
        return back
    end, 'The reconnection after a drop of the client', RoomTests.kReconnectionBound)
end)

RoomTests.add('A room ends with the code of the server and with consent', function(join)
    local room = join()
    local ended
    room:onLeave(function(code)
        ended = code
    end)
    room:send('end')
    Check.wait(function()
        return ended
    end, 'The end')
    Check.equal(ended, 4321, 'The code of the end')
    Check.that(not room.connected, 'The room is still connected.')
    Check.equal(Check.value(join():leave(), 'A leave with consent'), 4000, 'The code of a leave with consent')
end)

return RoomTests
