-- What `predict:attachAll` returns: it attaches every item that a collection of the state adds and detaches every item that it removes, until `disconnect()` detaches every item it attached. Its property `connected` is `true` until then or until the prediction is destroyed.
local Attachment = {}
Attachment.__index = Attachment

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
