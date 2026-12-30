-- The options of a session, read and checked before anything of the session exists. Every function raises its error at the code of the app that called `networkReplication.newSession`, through the levels that each one names.
local Packet = require('network-replication.packet')

local Options = {}

Options.kSession = {peer = true, authority = true, players = true, types = true, calls = true, step = true, accept = true, data = true, stepRate = true, sendInterval = true, bytesPerStep = true, packetSize = true, history = true, extrapolation = true, maxObjects = true, timeout = true, returnTime = true, migration = true, minViewDelay = true, maxViewDelay = true}
Options.kCall = {name = true, caller = true, reliable = true}
Options.kCallers = {authority = true, owner = true, anyone = true}
Options.kMaxCalls = 255
Options.kMaxName = 64

-- Checks that a table of options names only known keys, raising at the caller `level` levels up.
function Options.checkKeys(options, known, name, level)
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), level)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', level)
        end
    end
end

-- Reads an integer option within its bounds, or its default.
function Options.integer(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if math.type(value) ~= 'integer' or value < low or value > high then
        error(string.format('The option "%s" of "networkReplication.newSession" is an integer from %d to %d.', key, low, high), 3)
    end
    return value
end

-- Reads a number option within its bounds, or its default.
function Options.number(options, key, default, low, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if type(value) ~= 'number' or value ~= value or value < low or value > high then
        error(string.format('The option "%s" of "networkReplication.newSession" is a number from %g to %g.', key, low, high), 3)
    end
    return value
end

-- Reads a number option above `0` and at most `high`, or its default.
function Options.positive(options, key, default, high)
    local value = options[key]
    if value == nil then
        return default
    end
    if type(value) ~= 'number' or value ~= value or value <= 0 or value > high then
        error(string.format('The option "%s" of "networkReplication.newSession" is a number above 0 and at most %g.', key, high), 3)
    end
    return value
end

function Options.callback(options, key, meaning)
    local value = options[key]
    if value ~= nil and type(value) ~= 'function' then
        error(string.format('The option "%s" of "networkReplication.newSession" is %s, not a %s.', key, meaning, type(value)), 3)
    end
    return value
end

-- Tells which player decides the state of the match: the server of a session with clients, and the member that the options name in a session of members. A client without the option follows the first player that it reaches, which is its server.
function Options.authority(options, peer)
    local authority = options.authority
    if authority ~= nil and (math.type(authority) ~= 'integer' or authority < 1) then
        error('The option "authority" of "networkReplication.newSession" is the ID of a player of the peer, above 0.', 3)
    end
    if peer.role == 'server' then
        if authority ~= nil and authority ~= peer.localPlayer then
            error('The server of a peer is the authority of its session, so it takes no option "authority".', 3)
        end
        return peer.localPlayer
    end
    if peer.role == 'member' and authority == nil then
        error('A session of members needs the option "authority", the ID of the member that decides the state, the same on every machine.', 3)
    end
    if peer.role == 'client' and authority == peer.localPlayer then
        error('A client is not the authority of a session, which is its server.', 3)
    end
    return authority
end

-- Tells whether another player goes on as the authority once the one of the match leaves, or the function that names it, which needs members, since a client reaches its server alone.
function Options.migration(options, peer)
    local migration = options.migration
    if migration ~= nil and type(migration) ~= 'boolean' and type(migration) ~= 'function' then
        error('The option "migration" of "networkReplication.newSession" is a boolean or a function, not a ' .. type(migration) .. '.', 3)
    end
    if migration and peer.role ~= 'member' then
        error('The option "migration" of "networkReplication.newSession" needs a peer of the role "member", since a client does not reach the other clients that could go on.', 3)
    end
    return migration or false
end

-- Reads the IDs of the players that the peer reached before the session read it.
function Options.players(options)
    local players = options.players
    if players == nil then
        return {}
    end
    if type(players) ~= 'table' then
        error('The option "players" of "networkReplication.newSession" is the list of the IDs of the players that the peer reached already, not a ' .. type(players) .. '.', 3)
    end
    local ids = {}
    for index, player in ipairs(players) do
        if math.type(player) ~= 'integer' or player < 1 then
            error(string.format('The item %d of the option "players" of "networkReplication.newSession" is not the ID of a player, an integer above 0.', index), 3)
        end
        ids[index] = player
    end
    return ids
end

-- Reads the calls of the match, whose index in the list names them in a packet, and returns them by index, by name and as the text that the players compare as they meet.
function Options.calls(options)
    local calls = options.calls
    if calls == nil then
        return {}, {}, ''
    end
    if type(calls) ~= 'table' or #calls > Options.kMaxCalls then
        error(string.format('The option "calls" of "networkReplication.newSession" is a list of at most %d calls, in the same order on every machine.', Options.kMaxCalls), 3)
    end

    local list = {}
    local byName = {}
    local text = {}
    for index, call in ipairs(calls) do
        Options.checkKeys(call, Options.kCall, 'networkReplication.newSession.calls', 4)
        local name = call.name
        if type(name) ~= 'string' or name == '' or #name > Options.kMaxName or byName[name] then
            error(string.format('The call %d of "networkReplication.newSession" needs a "name" of 1 to %d bytes that no other call has.', index, Options.kMaxName), 3)
        end
        local caller = call.caller or 'authority'
        if not Options.kCallers[caller] then
            error(string.format('The "caller" of the call "%s" is "authority", "owner" or "anyone", not "%s".', name, tostring(caller)), 3)
        end
        if call.reliable ~= nil and type(call.reliable) ~= 'boolean' then
            error(string.format('The option "reliable" of the call "%s" is a boolean, not a %s.', name, type(call.reliable)), 3)
        end

        local reliable = call.reliable ~= false
        list[index] = {name = name, index = index, caller = caller, reliable = reliable, channel = reliable and Packet.kReliable or Packet.kUnreliable}
        byName[name] = list[index]
        text[index] = string.format('%s:%s:%s', name, caller, reliable and 'reliable' or 'unreliable')
    end
    return list, byName, table.concat(text, '\n')
end

return Options
