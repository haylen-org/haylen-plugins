-- The transport `ws` of a room, a WebSocket whose one reliable channel carries every message as a binary frame, as the `WebSocketTransport` of the SDK. The address of the room names the seat that the connection takes.
local log = require('haylen.log')
local net = require('haylen.net')

local WebSocketTransport = {}
WebSocketTransport.__index = WebSocketTransport

WebSocketTransport.warnedUnreliable = false

-- Opens the connection to the address of a room. It calls `handlers.message(data)` for every message, `handlers.failed(failure)` with the failure `{code, message}` when the connection fails and `handlers.closed(code, reason)` once, last.
function WebSocketTransport.new(url, handlers)
    local socket = net.connectWebSocket(url)
    socket:on('message', function(data, binary)
        if binary then
            handlers.message(data)
        end
    end)
    socket:on('error', handlers.failed)
    socket:on('closed', handlers.closed)
    return setmetatable({socket = socket}, WebSocketTransport)
end

-- Tells whether a message leaves at once.
function WebSocketTransport:isOpen()
    return self.socket.state == 'open'
end

function WebSocketTransport:send(data)
    self.socket:sendBinary(data)
end

-- Sends a message that may be lost, which a WebSocket carries on its reliable channel, as in the SDK.
function WebSocketTransport:sendUnreliable(data)
    if not WebSocketTransport.warnedUnreliable then
        WebSocketTransport.warnedUnreliable = true
        log.warning('The WebSocket of a Colyseus room has no unreliable channel, so the messages that may be lost travel on its reliable channel. The transport "h3" carries them as datagrams.')
    end
    self.socket:sendBinary(data)
end

function WebSocketTransport:close(code)
    self.socket:close(code)
end

return WebSocketTransport
