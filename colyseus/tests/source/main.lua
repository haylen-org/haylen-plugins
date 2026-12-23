-- The tests of the Colyseus plugin, which "haylen app build tests --target player" builds and the headless player runs. The tests of the rooms play against the server of the folder `server`, on this machine or on the address of the launch argument "--server", and the argument "--only" picks the parts "codec", "ws" or "h3", separated by commas. The app quits with the status 1 when a test fails.
local async = require('async')
local colyseus = require('colyseus')
local haylen = require('haylen')
local http = require('http')
local json = require('json')
local Check = require('check')
local ClientTests = require('client-tests')
local CodecTests = require('codec-tests')
local RoomTests = require('room-tests')

local Tests = {}

Tests.kPorts = {ws = 2567, h3 = 2568, seats = 2569}
Tests.passed = 0
Tests.failed = 0
Tests.rooms = {}

function Tests.readArguments()
    local options = {server = '127.0.0.1', only = 'codec,ws,h3'}
    local arguments = haylen.launchArguments()
    for index, argument in ipairs(arguments) do
        local name = string.match(argument, '^%-%-(%a+)$')
        if name ~= nil and options[name] ~= nil and arguments[index + 1] ~= nil then
            options[name] = arguments[index + 1]
        end
    end
    return options
end

-- Runs the cases of a part one after the other, each with the values that follow the cases.
function Tests.run(part, cases, ...)
    for _, case in ipairs(cases) do
        local passed, message = pcall(case.run, ...)
        if passed then
            Tests.passed = Tests.passed + 1
            print(string.format('Passed with "%s": %s.', part, case.name))
        else
            Tests.failed = Tests.failed + 1
            print(string.format('Failed with "%s": %s. %s', part, case.name, tostring(message)))
        end
        Tests.leaveRooms()
    end
end

-- Joins a room for a case through the promise of its join.
function Tests.join(promise)
    local room = Check.value(promise, 'The join')
    Tests.rooms[#Tests.rooms + 1] = room
    return room
end

-- Leaves the rooms that a case joined, so the next one starts without them.
function Tests.leaveRooms()
    for _, room in ipairs(Tests.rooms) do
        room:leave():await()
    end
    Tests.rooms = {}
end

function Tests.runWebSocket(server)
    local client = colyseus.Client.new(string.format('ws://%s:%d', server, Tests.kPorts.ws))
    Tests.run('ws', ClientTests.cases, client)
    Tests.run('ws', RoomTests.cases, function()
        return Tests.join(client:create('test'))
    end, 'ws')
end

-- Joins the rooms with seats that the server gives over plain HTTP, since no device trusts the certificate that it signs for itself, while the session of each room trusts the fingerprint of its seat.
function Tests.runWebTransport(server)
    local client = colyseus.Client.new(string.format('https://%s:%d', server, Tests.kPorts.h3), {protocol = 'h3'})
    Tests.run('h3', RoomTests.cases, function()
        local answer = Check.value(http.client.request({url = string.format('http://%s:%d/seats/test', server, Tests.kPorts.seats), method = 'POST'}), 'The seat')
        return Tests.join(client:consumeSeatReservation(json.decode(answer.body)))
    end, 'h3')
end

function Tests.main()
    local options = Tests.readArguments()
    local parts = {}
    for part in string.gmatch(options.only, '[^,]+') do
        parts[part] = true
    end
    async.spawn(function()
        if parts.codec then
            Tests.run('codec', CodecTests.cases)
        end
        if parts.ws then
            Tests.runWebSocket(options.server)
        end
        if parts.h3 then
            Tests.runWebTransport(options.server)
        end
        print(string.format('%d of %d tests of the Colyseus plugin passed.', Tests.passed, Tests.passed + Tests.failed))
        haylen.quit({status = Tests.failed == 0 and 0 or 1})
    end)
end

Tests.main()
