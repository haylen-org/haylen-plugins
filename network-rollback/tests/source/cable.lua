-- The peer of a player of the tests, whose connection the test takes away and gives back, as a phone in a lift loses it. It tells the players what the transports of the engine tell them, and refuses a message to a player that left, as they do.
local Cable = {}
Cable.__index = Cable

function Cable.new(peer)
    return setmetatable({peer = peer, localPlayer = peer.localPlayer, role = peer.role, news = {}, lost = {}, told = {}}, Cable)
end

-- Takes the connection of a player away from the others, who hear that it may return.
function Cable.lose(cables, player)
    Cable.tell(cables, player, {kind = 'left', mayReturn = true}, true)
end

-- Gives a player its connection back, as the player that it was or as a new one.
function Cable.bring(cables, player, returned)
    Cable.tell(cables, player, {kind = 'joined', returned = returned}, nil)
end

-- Tells everyone that the place of a player is gone.
function Cable.forget(cables, player)
    Cable.tell(cables, player, {kind = 'left', mayReturn = false}, true)
end

function Cable.tell(cables, player, event, lost)
    local own = cables[player]
    for index, other in ipairs(cables) do
        if index ~= player and (own.role ~= 'client' or other.role ~= 'client') then
            own:hear(other.localPlayer, event, lost)
            other:hear(own.localPlayer, event, lost)
        end
    end
end

function Cable:hear(player, event, lost)
    self.lost[player] = lost
    self.news[#self.news + 1] = {kind = event.kind, player = player, mayReturn = event.mayReturn, returned = event.returned}
end

function Cable:receive()
    local events = self.news
    self.news = {}
    for _, event in ipairs(events) do
        self.told[event.player] = event.kind == 'left' or nil
    end
    for _, event in ipairs(self.peer:receive()) do
        if not self.lost[event.player] then
            events[#events + 1] = event
        end
    end
    return events
end

function Cable:send(player, data, options)
    if self.told[player] then
        error('The player ' .. player .. ' left, so no message reaches it.', 2)
    end
    if not self.lost[player] then
        self.peer:send(player, data, options)
    end
end

function Cable:maxMessageSize(channel)
    return self.peer:maxMessageSize(channel)
end

function Cable:disconnect(player)
    self.peer:disconnect(player)
end

function Cable:close()
    self.peer:close()
end

return Cable
