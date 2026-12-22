-- A client of a Colyseus server at one endpoint: it asks the matchmaker of the server for a seat in a room over HTTP and joins the room over a WebSocket, with `client.http` for the other routes of the server.
local async = require('async')
local haylen = require('haylen')
local datetime = require('datetime')
local net = require('haylen.net')
local Auth = require('colyseus.auth')
local Call = require('colyseus.call')
local HttpClient = require('colyseus.http-client')
local OwnerWatch = require('colyseus.owner-watch')
local Protocol = require('colyseus.protocol')
local Room = require('colyseus.room')

local Client = {}
Client.__index = Client

Client.kDefaultEndpoint = 'ws://127.0.0.1:2567'
Client.kOptions = {headers = true, protocol = true, owner = true}
Client.kSettings = {hostname = true, secure = true, port = true, pathname = true, searchParams = true}
Client.kJoinTimeout = 30
Client.kLatencyOptions = {pingCount = true, owner = true, cancel = true, timeout = true}
Client.kLatencyTimeout = 1.5

-- Makes a client of the server at `endpoint`, an address such as `wss://play.example.com` or a table of settings, with the headers of its HTTP requests and its transport in `options`.
function Client.new(endpoint, options)
    options = Room.checkOptions(options, Client.kOptions, 'colyseus.newClient', 4)
    local protocol = options.protocol or 'ws'
    if protocol == 'h3' then
        error('The engine has no WebTransport client that carries the streams of Colyseus, so the transport "h3" is unsupported. Use the transport "ws".', 3)
    elseif protocol ~= 'ws' then
        error(string.format('The transport of a Colyseus client is "ws" or "h3", not "%s".', tostring(protocol)), 3)
    end
    local client = setmetatable({settings = Client.settingsOf(endpoint or Client.kDefaultEndpoint), ended = false, rooms = {}, calls = setmetatable({}, {__mode = 'k'})}, Client)
    client.http = HttpClient.new(client, options.headers)
    client.auth = Auth.new(client.http)
    if options.owner ~= nil then
        client.ownerWatch = OwnerWatch.new(options.owner, function()
            client:finish()
        end)
    end
    return client
end

-- Follows a call of the client, which fails with the code `cancelled` once the owner of the client ended.
function Client:track(call)
    if self.ended then
        call:stop('cancelled', string.format('The call "%s" was cancelled, because the owner of its Colyseus client ended.', call.name))
        return
    end
    self.calls[call] = true
end

-- Ends the client with its owner: every room it joined leaves with consent, every call it waits for fails with the code `cancelled` and every listener of its authentication ends.
function Client:finish()
    if self.ended then
        return
    end
    self.ended = true
    local calls = {}
    for call in pairs(self.calls) do
        calls[#calls + 1] = call
    end
    self.calls = setmetatable({}, {__mode = 'k'})
    for _, call in ipairs(calls) do
        call:stop('cancelled', string.format('The call "%s" was cancelled, because the owner of its Colyseus client ended.', call.name))
    end
    local rooms = {}
    for room in pairs(self.rooms) do
        rooms[#rooms + 1] = room
    end
    for _, room in ipairs(rooms) do
        room:leave()
    end
    self.auth.changeSignal:clear()
end

-- Reads an endpoint as an address of the schemes `ws`, `wss`, `http` or `https`, or as a table with `hostname`, `secure`, `port`, `pathname` and `searchParams`.
function Client.settingsOf(endpoint)
    if type(endpoint) == 'table' then
        for key in pairs(endpoint) do
            if not Client.kSettings[key] then
                error('Unknown setting "' .. tostring(key) .. '" of a Colyseus endpoint.', 4)
            end
        end
        if type(endpoint.hostname) ~= 'string' or endpoint.hostname == '' then
            error('The settings of a Colyseus endpoint name its "hostname".', 4)
        end
        local secure = endpoint.secure == true
        return {hostname = endpoint.hostname, secure = secure, port = endpoint.port or (secure and 443 or 80), pathname = string.gsub(endpoint.pathname or '', '/$', ''), searchParams = endpoint.searchParams}
    end
    if type(endpoint) ~= 'string' then
        error(string.format('The endpoint of a Colyseus client is an address or a table of settings, not a %s.', type(endpoint)), 4)
    end
    local scheme, rest = string.match(endpoint, '^(%a[%w+.-]*)://(.+)$')
    scheme = scheme and string.lower(scheme)
    if scheme ~= 'ws' and scheme ~= 'wss' and scheme ~= 'http' and scheme ~= 'https' then
        error(string.format('The Colyseus endpoint "%s" starts with "ws://", "wss://", "http://" or "https://".', endpoint), 4)
    end
    local secure = scheme == 'wss' or scheme == 'https'
    local authority, path = string.match(rest, '^([^/?#]*)(.*)$')
    local query = string.match(path, '%?([^#]*)')
    path = string.gsub(path, '[?#].*$', '')
    local hostname, port = string.match(authority, '^(%[[^%]]+%]):?(%d*)$')
    if hostname == nil then
        hostname, port = string.match(authority, '^([^:]+):?(%d*)$')
    end
    if hostname == nil then
        error(string.format('The Colyseus endpoint "%s" names no host.', endpoint), 4)
    end
    return {hostname = hostname, secure = secure, port = tonumber(port) or (secure and 443 or 80), pathname = string.gsub(path, '/$', ''), searchParams = query ~= '' and query or nil}
end

function Client.encodeComponent(value)
    return (string.gsub(tostring(value), '[^%w%-%._~]', function(character)
        return string.format('%%%02X', string.byte(character))
    end))
end

function Client:portSuffix()
    local port = self.settings.port
    if (self.settings.secure and port == 443) or (not self.settings.secure and port == 80) then
        return ''
    end
    return ':' .. tostring(port)
end

-- Returns the address of a route of the server over HTTP.
function Client:httpEndpoint(path)
    local settings = self.settings
    if string.sub(path, 1, 1) ~= '/' then
        path = '/' .. path
    end
    local url = (settings.secure and 'https' or 'http') .. '://' .. settings.hostname .. self:portSuffix() .. settings.pathname .. path
    if settings.searchParams ~= nil then
        url = url .. (string.find(path, '?', 1, true) and '&' or '?') .. settings.searchParams
    end
    return url
end

-- Returns the address of the WebSocket of a room of a seat reservation, with the query `parameters`.
function Client:roomEndpoint(reservation, parameters)
    local settings = self.settings
    local query = {}
    if settings.searchParams ~= nil then
        query[1] = settings.searchParams
    end
    local names = {}
    for name in pairs(parameters) do
        names[#names + 1] = name
    end
    table.sort(names)
    for _, name in ipairs(names) do
        query[#query + 1] = Client.encodeComponent(name) .. '=' .. Client.encodeComponent(parameters[name])
    end
    if self.http.authToken ~= nil then
        query[#query + 1] = '_authToken=' .. Client.encodeComponent(self.http.authToken)
    end
    local base
    if reservation.publicAddress ~= nil then
        base = reservation.publicAddress
    else
        base = settings.hostname .. self:portSuffix() .. settings.pathname
    end
    local path = '/' .. Client.encodeComponent(reservation.processId or '') .. '/' .. Client.encodeComponent(reservation.roomId)
    return (settings.secure and 'wss' or 'ws') .. '://' .. base .. path .. '?' .. table.concat(query, '&')
end

-- Joins a room of the name, or creates one when none takes the client, and resolves with the `Room` once the server welcomes the client.
function Client:joinOrCreateAsync(roomName, joinOptions, options)
    return self:matchmake('joinOrCreate', roomName, joinOptions, options, 'client:joinOrCreateAsync')
end

-- Creates a room of the name and joins it.
function Client:createAsync(roomName, joinOptions, options)
    return self:matchmake('create', roomName, joinOptions, options, 'client:createAsync')
end

-- Joins a room of the name that exists, which fails when none takes the client.
function Client:joinAsync(roomName, joinOptions, options)
    return self:matchmake('join', roomName, joinOptions, options, 'client:joinAsync')
end

-- Joins the room of an ID, such as a private room whose ID another player shares.
function Client:joinByIdAsync(roomId, joinOptions, options)
    return self:matchmake('joinById', roomId, joinOptions, options, 'client:joinByIdAsync')
end

-- Joins again a room that the client left without consent, with the `room.reconnectionToken` that it had, such as after the app restarted.
function Client:reconnectAsync(reconnectionToken, options)
    if type(reconnectionToken) ~= 'string' then
        error(string.format('The reconnection token of "client:reconnectAsync" is a string, not a %s.', type(reconnectionToken)), 2)
    end
    local roomId, token = string.match(reconnectionToken, '^([^:]+):(.+)$')
    if roomId == nil then
        error('The reconnection token of "client:reconnectAsync" is the "room.reconnectionToken" of a room, an ID and a token joined by ":".', 2)
    end
    return self:matchmake('reconnect', roomId, {reconnectionToken = token}, options, 'client:reconnectAsync')
end

function Client:matchmake(method, roomName, joinOptions, options, name)
    if type(roomName) ~= 'string' or roomName == '' then
        error(string.format('The room of "%s" is a name or an ID, not a %s.', name, type(roomName)), 3)
    end
    if joinOptions ~= nil and type(joinOptions) ~= 'table' then
        error(string.format('The join options of "%s" are a table, not a %s.', name, type(joinOptions)), 3)
    end
    options = Room.checkOptions(options, Call.kOptions, name, 4)
    local timeout = Call.timeout(options, Client.kJoinTimeout, name, 4)
    local request = haylen.newCancellation()
    local call = Call.new(name, function()
        request:cancel()
    end)
    local path = '/matchmake/' .. method .. '/' .. Client.encodeComponent(roomName)
    local promise = call:start(timeout, options)
    self:track(call)
    if call.settled then
        return promise
    end
    async.spawn(function()
        local response, message, failure = self.http:postAsync(path, {body = joinOptions or {}, timeout = timeout, cancel = request}):await()
        if call.settled then
            return
        end
        if response == nil then
            failure = failure or {code = 'network', message = message}
            call:reject(failure.code, failure.message, failure.data)
            return
        end
        local reservation = response.data
        if method == 'reconnect' and type(reservation) == 'table' then
            reservation.reconnectionToken = joinOptions.reconnectionToken
        end
        self:seat(reservation, call, options.owner)
    end)
    return promise
end

-- Joins the room of a seat reservation that the matchmaker of the server made, such as one that a server of the app asked for on behalf of the player.
function Client:consumeSeatReservationAsync(reservation, options)
    if type(reservation) ~= 'table' then
        error(string.format('The seat reservation of "client:consumeSeatReservationAsync" is a table, not a %s.', type(reservation)), 2)
    end
    options = Room.checkOptions(options, Call.kOptions, 'client:consumeSeatReservationAsync', 3)
    local timeout = Call.timeout(options, Client.kJoinTimeout, 'client:consumeSeatReservationAsync', 3)
    local call = Call.new('client:consumeSeatReservationAsync')
    local promise = call:start(timeout, options)
    self:track(call)
    if not call.settled then
        self:seat(reservation, call, options.owner)
    end
    return promise
end

-- Makes the room of a seat reservation, which leaves once `owner` or the owner of the client ends, and connects it.
function Client:seat(reservation, call, owner)
    if type(reservation) ~= 'table' or type(reservation.roomId) ~= 'string' or type(reservation.sessionId) ~= 'string' or type(reservation.name) ~= 'string' then
        call:reject('server', 'The seat reservation of the Colyseus server lacks the name, the room ID or the session ID of the room.', reservation)
        return
    end
    local room = Room.new(self, reservation, owner)
    self.rooms[room] = true
    call.abort = function()
        room:finish(Protocol.kCloseCodes.consented)
    end
    local parameters = {sessionId = reservation.sessionId}
    if reservation.reconnectionToken ~= nil then
        parameters.reconnectionToken = reservation.reconnectionToken
    end
    room:connect(self:roomEndpoint(reservation, parameters), call)
end

-- Measures the round trip to the server over a WebSocket of its own and resolves with it in milliseconds, the average of `pingCount` pings.
function Client:latencyAsync(options)
    options = Room.checkOptions(options, Client.kLatencyOptions, 'client:latencyAsync', 3)
    local timeout = Call.timeout(options, Client.kLatencyTimeout, 'client:latencyAsync', 3)
    local pingCount = options.pingCount or 1
    if math.type(pingCount) ~= 'integer' or pingCount < 1 then
        error('The option "pingCount" of "client:latencyAsync" is a whole number from 1.', 2)
    end
    local address = string.gsub(self:httpEndpoint(''), '^http', 'ws')
    local socket = net.connectWebSocket(address)
    local call = Call.new('client:latencyAsync', function()
        socket:close()
    end)
    self:track(call)
    local latencies = {}
    local sentAt = 0
    local ping = function()
        sentAt = datetime.now():millis()
        socket:sendBinary(string.char(Protocol.kPing))
    end
    socket:on('connected', ping)
    socket:on('message', function()
        latencies[#latencies + 1] = datetime.now():millis() - sentAt
        if #latencies < pingCount then
            ping()
            return
        end
        local total = 0
        for _, latency in ipairs(latencies) do
            total = total + latency
        end
        call:resolve(total / #latencies)
        socket:close()
    end)
    socket:on('error', function(message)
        call:reject('connection', 'The latency of the Colyseus server could not be measured: ' .. message)
    end)
    socket:on('closed', function(code)
        call:reject('closed', string.format('The Colyseus server closed the connection with the code %d before it answered every ping.', code))
    end)
    return call:start(timeout, options)
end

return Client
