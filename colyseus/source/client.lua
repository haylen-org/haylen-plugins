-- A client of a Colyseus server at one endpoint, with the names and the signatures of the official SDK: it asks the matchmaker of the server for a seat in a room over HTTP and joins the room over a WebSocket or a WebTransport session, with `client.http` for the other routes of the server.
local async = require('async')
local haylen = require('haylen')
local Auth = require('colyseus.auth')
local Call = require('colyseus.call')
local H3Transport = require('colyseus.transport.h3-transport')
local HttpClient = require('colyseus.http-client')
local LatencyProbe = require('colyseus.latency-probe')
local OwnerWatch = require('colyseus.owner-watch')
local Protocol = require('colyseus.protocol')
local Room = require('colyseus.room')
local WebSocketTransport = require('colyseus.transport.web-socket-transport')

local Client = {}
Client.__index = Client

-- The version of the protocol of Colyseus that the client speaks, as `Client.VERSION` of the SDK.
Client.VERSION = '0.18'

Client.kDefaultEndpoint = 'ws://127.0.0.1:2567'
Client.kOptions = {headers = true, urlBuilder = true, protocol = true, owner = true}
Client.kSettings = {hostname = true, secure = true, port = true, pathname = true, searchParams = true, protocol = true}
Client.kJoinTimeout = 30000
Client.kLatencyOptions = {protocol = true, pingCount = true, owner = true, cancel = true, timeout = true}
Client.kLatencyTimeouts = {ws = 1500, h3 = 5000}

-- Makes a client of the server at `endpoint`, an address such as `wss://play.example.com` or a table of settings, with the headers of its HTTP requests, the `urlBuilder` of its addresses and its transport in `options`. The client ends once its `owner`, or the default owner of Haylen, ends.
function Client.new(endpoint, options)
    if endpoint ~= nil and type(endpoint) ~= 'string' and type(endpoint) ~= 'table' then
        error(string.format('The endpoint of "colyseus.Client.new" is an address or a table of settings, not a %s.', type(endpoint)), 2)
    end
    options = Room.checkOptions(options, Client.kOptions, 'colyseus.Client.new', 3)
    if options.urlBuilder ~= nil and type(options.urlBuilder) ~= 'function' then
        error(string.format('The option "urlBuilder" of "colyseus.Client.new" is a function, not a %s.', type(options.urlBuilder)), 2)
    end
    local settings = Client.settingsOf(endpoint or Client.kDefaultEndpoint)
    settings.protocol = Client.checkProtocol(options.protocol or settings.protocol, settings.secure, 'colyseus.Client.new', 3)
    local client = setmetatable({settings = settings, urlBuilder = options.urlBuilder, ended = false, rooms = {}, calls = setmetatable({}, {__mode = 'k'})}, Client)
    client.http = HttpClient.new(client, options.headers)
    client.auth = Auth.new(client.http)
    client.ownerWatch = OwnerWatch.new(options.owner, function()
        client:finish()
    end)
    return client
end

-- Returns a transport, `ws` when none is given, after it checks that it exists and that the endpoint is `secure` for `h3`, whose sessions always run over TLS, raising at the caller `level` levels up.
function Client.checkProtocol(protocol, secure, name, level)
    if protocol == nil then
        return 'ws'
    end
    if protocol ~= 'ws' and protocol ~= 'h3' then
        error(string.format('The transport of "%s" is "ws" or "h3", not "%s".', name, tostring(protocol)), level)
    end
    if protocol == 'h3' and not secure then
        error(string.format('The transport "h3" of "%s" needs a secure endpoint, an address that starts with "https://" or "wss://".', name), level)
    end
    return protocol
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
        room:leaveWithConsent()
    end
    self.auth.changeSignal:clear()
end

-- Reads an endpoint as an address of the schemes `ws`, `wss`, `http` or `https`, or as a table with `hostname`, `secure`, `port`, `pathname`, `searchParams` and `protocol`.
function Client.settingsOf(endpoint)
    if type(endpoint) == 'table' then
        for key in pairs(endpoint) do
            if not Client.kSettings[key] then
                error('Unknown setting "' .. tostring(key) .. '" of a Colyseus endpoint.', 3)
            end
        end
        if type(endpoint.hostname) ~= 'string' or endpoint.hostname == '' then
            error('The settings of a Colyseus endpoint name its "hostname".', 3)
        end
        local secure = endpoint.secure == true
        return {hostname = endpoint.hostname, secure = secure, port = endpoint.port or (secure and 443 or 80), pathname = (string.gsub(endpoint.pathname or '', '/$', '')), searchParams = endpoint.searchParams, protocol = endpoint.protocol}
    end
    if type(endpoint) ~= 'string' then
        error(string.format('The endpoint of a Colyseus client is an address or a table of settings, not a %s.', type(endpoint)), 3)
    end
    local scheme, rest = string.match(endpoint, '^(%a[%w+.-]*)://(.+)$')
    scheme = scheme and string.lower(scheme)
    if scheme ~= 'ws' and scheme ~= 'wss' and scheme ~= 'http' and scheme ~= 'https' then
        error(string.format('The Colyseus endpoint "%s" starts with "ws://", "wss://", "http://" or "https://".', endpoint), 3)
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
        error(string.format('The Colyseus endpoint "%s" names no host.', endpoint), 3)
    end
    return {hostname = hostname, secure = secure, port = tonumber(port) or (secure and 443 or 80), pathname = (string.gsub(path, '/$', '')), searchParams = query ~= '' and query or nil}
end

function Client:portSuffix()
    local port = self.settings.port
    if (self.settings.secure and port == 443) or (not self.settings.secure and port == 80) then
        return ''
    end
    return ':' .. tostring(port)
end

-- Returns the address of a route of the server over HTTP, through the `urlBuilder` of the client when it has one.
function Client:httpEndpoint(path)
    local settings = self.settings
    if string.sub(path, 1, 1) ~= '/' then
        path = '/' .. path
    end
    local url = (settings.secure and 'https' or 'http') .. '://' .. settings.hostname .. self:portSuffix() .. settings.pathname .. path
    if settings.searchParams ~= nil then
        url = url .. (string.find(path, '?', 1, true) and '&' or '?') .. settings.searchParams
    end
    return self:buildUrl(url)
end

-- Hands an address to the `urlBuilder` of the client, such as one that routes every address through a proxy, and checks what it returns.
function Client:buildUrl(url)
    if self.urlBuilder == nil then
        return url
    end
    local built = self.urlBuilder(url)
    if type(built) ~= 'string' or built == '' then
        error(string.format('The "urlBuilder" of the Colyseus client returned a %s for the address "%s", not an address.', type(built), url), 0)
    end
    return built
end

-- Returns the address of the connection of a room of a seat reservation, with the query `parameters`, through the `urlBuilder` of the client when it has one.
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
        query[#query + 1] = HttpClient.encodeComponent(name) .. '=' .. HttpClient.encodeComponent(parameters[name])
    end
    if self.http.authToken ~= nil then
        query[#query + 1] = '_authToken=' .. HttpClient.encodeComponent(self.http.authToken)
    end
    local base
    if reservation.publicAddress ~= nil then
        base = reservation.publicAddress
    else
        base = settings.hostname .. self:portSuffix() .. settings.pathname
    end
    local path = '/' .. HttpClient.encodeComponent(reservation.processId or '') .. '/' .. HttpClient.encodeComponent(reservation.roomId)
    local scheme = settings.protocol == 'h3' and 'http' or 'ws'
    return self:buildUrl(scheme .. (settings.secure and 's' or '') .. '://' .. base .. path .. '?' .. table.concat(query, '&'))
end

-- Opens the connection of the seat of a reservation over the transport of the client, with the `reconnectionToken` and the `skipHandshake` of `reconnection`. A WebSocket names the seat in its address and a WebTransport session on its stream.
function Client:openTransport(reservation, reconnection, handlers)
    if self.settings.protocol == 'h3' then
        local seat = {
            roomId = reservation.roomId,
            sessionId = reservation.sessionId,
            reconnectionToken = reconnection.reconnectionToken,
            skipHandshake = reconnection.skipHandshake,
        }
        return H3Transport.new(self:roomEndpoint(reservation, {}), seat, reservation.fingerprint, handlers)
    end
    local parameters = {
        sessionId = reservation.sessionId,
        reconnectionToken = reconnection.reconnectionToken,
        skipHandshake = reconnection.skipHandshake and '1' or nil,
    }
    return WebSocketTransport.new(self:roomEndpoint(reservation, parameters), handlers)
end

-- Joins a room of the name, or creates one when none takes the client, and resolves with the `Room` once the server welcomes the client.
function Client:joinOrCreate(roomName, joinOptions, options)
    return self:matchmake('joinOrCreate', roomName, joinOptions, options, 'client:joinOrCreate')
end

-- Creates a room of the name and joins it.
function Client:create(roomName, joinOptions, options)
    return self:matchmake('create', roomName, joinOptions, options, 'client:create')
end

-- Joins a room of the name that exists, which fails when none takes the client.
function Client:join(roomName, joinOptions, options)
    return self:matchmake('join', roomName, joinOptions, options, 'client:join')
end

-- Joins the room of an ID, such as a private room whose ID another player shares.
function Client:joinById(roomId, joinOptions, options)
    return self:matchmake('joinById', roomId, joinOptions, options, 'client:joinById')
end

-- Joins again a room that the client left without consent, with the `room.reconnectionToken` that it had, such as after the app restarted.
function Client:reconnect(reconnectionToken, options)
    if type(reconnectionToken) ~= 'string' then
        error(string.format('The reconnection token of "client:reconnect" is a string, not a %s.', type(reconnectionToken)), 2)
    end
    local roomId, token = string.match(reconnectionToken, '^([^:]+):(.+)$')
    if roomId == nil then
        error('The reconnection token of "client:reconnect" is the "room.reconnectionToken" of a room, an ID and a token joined by ":".', 2)
    end
    return self:matchmake('reconnect', roomId, {reconnectionToken = token}, options, 'client:reconnect')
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
    local path = '/matchmake/' .. method .. '/' .. HttpClient.encodeComponent(roomName)
    local promise = call:start(timeout, options)
    self:track(call)
    if call:isSettled() then
        return promise
    end
    async.spawn(function()
        local response, message, failure = self.http:post(path, {body = joinOptions or {}, timeout = timeout, cancel = request}):await()
        if call:isSettled() then
            return
        end
        if response == nil then
            failure = failure or {code = 'network', message = message}
            call:reject(failure.code, failure.message, failure.data)
            return
        end
        local reservation = response.data
        if type(reservation) == 'table' and reservation.error ~= nil then
            call:reject('server', string.format('The Colyseus server refused the join with the error %s. %s', tostring(reservation.code), tostring(reservation.error)), {status = response.status, code = reservation.code, body = reservation})
            return
        end
        if method == 'reconnect' and type(reservation) == 'table' then
            reservation.reconnectionToken = joinOptions.reconnectionToken
        end
        self:seat(reservation, call, options.owner)
    end)
    return promise
end

-- Joins the room of a seat reservation that the matchmaker of the server made, such as one that a server of the app asked for on behalf of the player.
function Client:consumeSeatReservation(reservation, options)
    if type(reservation) ~= 'table' then
        error(string.format('The seat reservation of "client:consumeSeatReservation" is a table, not a %s.', type(reservation)), 2)
    end
    options = Room.checkOptions(options, Call.kOptions, 'client:consumeSeatReservation', 3)
    local timeout = Call.timeout(options, Client.kJoinTimeout, 'client:consumeSeatReservation', 3)
    local call = Call.new('client:consumeSeatReservation')
    local promise = call:start(timeout, options)
    self:track(call)
    if not call:isSettled() then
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
    room:connect({reconnectionToken = reservation.reconnectionToken}, call)
end

-- Measures the round trip to the server over a connection of its own and resolves with it in milliseconds, the average of `pingCount` pings over the transport `ws` or the round trip that the session of the transport `h3` measures.
function Client:getLatency(options)
    options = Room.checkOptions(options, Client.kLatencyOptions, 'client:getLatency', 3)
    local protocol = Client.checkProtocol(options.protocol, self.settings.secure, 'client:getLatency', 3)
    local timeout = Call.timeout(options, Client.kLatencyTimeouts[protocol], 'client:getLatency', 3)
    local pingCount = options.pingCount or 1
    if math.type(pingCount) ~= 'integer' or pingCount < 1 then
        error('The option "pingCount" of "client:getLatency" is a whole number from 1.', 2)
    end
    local address = self:httpEndpoint('')
    local probe = LatencyProbe.new()
    local call = Call.new('client:getLatency', function()
        probe:close()
    end)
    self:track(call)
    if not call:isSettled() then
        probe:measure(call, protocol, address, pingCount)
    end
    return call:start(timeout, options)
end

return Client
