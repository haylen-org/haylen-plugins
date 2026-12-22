-- What `predict:attachAll` returns: it attaches every item that a collection of the state adds and detaches every item that it removes, until a call of it, or of its method `disconnect()`, detaches every item it attached, as the function that the SDK returns. Its property `connected` is `true` until then or until the prediction is disposed.
local Attachment = {}
Attachment.__index = Attachment

function Attachment.__call(self)
    self:disconnect()
end

function Attachment.new(predict)
    return setmetatable({predict = predict, children = {}, addListener = nil, removeListener = nil, connected = true}, Attachment)
end

function Attachment:disconnect()
    if not self.connected then
        return
    end
    self.connected = false
    self.addListener:disconnect()
    self.removeListener:disconnect()
    local children = self.children
    self.children = {}
    for child in pairs(children) do
        self.predict:detach(child)
    end
    self.predict.attachments[self] = nil
end

return Attachment
