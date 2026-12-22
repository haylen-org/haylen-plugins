-- What every registration of a listener of the plugin returns, as the function that the official SDK returns to remove one: calling it, or its method `disconnect()`, stops the listener, and its property `connected` is `true` until then or until its owner ends. A listener of the items of a collection that the state does not hold yet waits for the collection and then follows its items, as the same listener.
local Listener = {}

function Listener.__index(self, key)
    if key == 'connected' then
        local connection = rawget(self, 'connection')
        return connection ~= nil and connection.connected
    end
    return Listener[key]
end

function Listener.__call(self)
    self:disconnect()
end

function Listener.new(connection)
    return setmetatable({connection = connection}, Listener)
end

function Listener:disconnect()
    if self.connection ~= nil then
        self.connection:disconnect()
    end
end

return Listener
