-- A connection of its own that measures the round trip to a Colyseus server for `client:getLatency`: pings over a WebSocket, or the round trip that a WebTransport session measures itself.
local datetime = require('datetime')
local net = require('haylen.net')
local timer = require('haylen.timer')
local Call = require('colyseus.call')
local H3Transport = require('colyseus.transport.h3-transport')
local Protocol = require('colyseus.protocol')

local LatencyProbe = {}
LatencyProbe.__index = LatencyProbe

-- The seconds between two looks at the round trip of a session, which measures it once per second.
LatencyProbe.kInterval = 0.1

function LatencyProbe.new()
    return setmetatable({connection = nil, watcher = nil}, LatencyProbe)
end

-- Opens the connection to `address`, an address over HTTP, and settles `call` with the milliseconds of a round trip, the average of `pingCount` pings over the transport `ws`.
function LatencyProbe:measure(call, protocol, address, pingCount)
    local ok, failure = pcall(function()
        if protocol == 'h3' then
            self.connection = net.connectWebTransport(H3Transport.originOf(address))
        else
            self.connection = net.connectWebSocket((string.gsub(address, '^http', 'ws', 1)))
        end
    end)
    if not ok then
        self:fail(call, Call.failureOf(failure))
        return
    end

    self.connection:on('error', function(failure)
        self:fail(call, failure)
    end)
    self.connection:on('closed', function(code)
        call:reject('closed', string.format('The Colyseus server closed the connection with the code %d before it answered every ping.', code))
        self:close()
    end)
    if protocol == 'h3' then
        self:watch(call)
    else
        self:ping(call, pingCount)
    end
end

function LatencyProbe:ping(call, pingCount)
    local socket = self.connection
    local latencies = {}
    local sentAt = 0
    local ping = function()
        sentAt = datetime.now():millis()
        socket:sendBinary(string.char(Protocol.kPing))
    end
    socket:on('connected', ping)
    socket:on('message', function()
        if self.connection == nil then
            return
        end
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
        self:close()
    end)
end

-- Waits for the first round trip that the session measures. The session asks for no seat, so the server opens no room for it.
function LatencyProbe:watch(call)
    local session = self.connection
    self.watcher = timer.every(LatencyProbe.kInterval, function()
        if session.roundTrip > 0 then
            call:resolve(session.roundTrip * 1000)
            self:close()
        end
    end, {processMode = 'always', unscaled = true})
end

-- Rejects `call` for a failure `{code, message}` of the connection, whose code the app finds in the `data` of the failure.
function LatencyProbe:fail(call, failure)
    call:reject('connection', 'The latency of the Colyseus server could not be measured: ' .. failure.message, {code = failure.code})
    self:close()
end

function LatencyProbe:close()
    if self.watcher ~= nil then
        self.watcher:cancel()
        self.watcher = nil
    end
    if self.connection ~= nil then
        self.connection:close()
        self.connection = nil
    end
end

return LatencyProbe
