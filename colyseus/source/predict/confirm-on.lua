-- Confirms the events of a channel from changes of a collection of the root state: an item whose field takes a value, an item that the collection removes, or an item that it adds, optionally only one that belongs to this client.
local ConfirmOn = {}

ConfirmOn.kKeys = {collection = true, field = true, equals = true, event = true, mine = true}

-- Checks the settings of `confirmOn`, raising at the caller `level` levels up.
function ConfirmOn.check(settings, room, level)
    if type(settings) ~= 'table' then
        error(string.format('The option "confirmOn" of "predict:addEvent" is a table, not a %s.', type(settings)), level)
    end
    for key in pairs(settings) do
        if not ConfirmOn.kKeys[key] then
            error('Unknown option "' .. tostring(key) .. '".', level)
        end
    end
    if type(settings.collection) ~= 'string' then
        error('The "confirmOn" of "predict:addEvent" names the "collection" of the root state that confirms its events.', level)
    end
    if settings.field ~= nil then
        if type(settings.field) ~= 'string' or settings.equals == nil or settings.event ~= nil or settings.mine ~= nil then
            error('A "confirmOn" with a "field" confirms when the field takes the value "equals", and takes no "event" or "mine".', level)
        end
        return
    end
    if settings.event ~= 'add' and settings.event ~= 'remove' then
        error('A "confirmOn" confirms on a "field" that takes a value, or on the "event" "add" or "remove" of the collection.', level)
    end
    if settings.mine ~= nil then
        if settings.event ~= 'add' or type(settings.mine) ~= 'string' then
            error('The key "mine" of a "confirmOn" names the field of an added item that holds the session of its client, and takes the "event" "add".', level)
        end
        if room == nil then
            error('The key "mine" of a "confirmOn" compares with the session of a room, so it needs a prediction of a room. Confirm the events of a decoder with "channel:confirm".', level)
        end
    end
end

-- Connects the listeners that confirm the events of `channel` and returns them.
function ConfirmOn.wire(callbacks, channel, settings, room)
    local options = {owner = channel}
    local listeners = {}
    if settings.field ~= nil then
        local itemListeners = {}
        listeners[1] = callbacks:onAdd(settings.collection, function(child, key)
            if itemListeners[child] ~= nil then
                return
            end
            itemListeners[child] = callbacks:listen(child, settings.field, function(value)
                if value == settings.equals then
                    channel:confirm(key)
                end
            end, {immediate = false, owner = channel})
        end, options)
        listeners[2] = callbacks:onRemove(settings.collection, function(child)
            local listener = itemListeners[child]
            if listener ~= nil then
                listener:disconnect()
                itemListeners[child] = nil
            end
        end, options)
        listeners[3] = {
            disconnect = function()
                for _, listener in pairs(itemListeners) do
                    listener:disconnect()
                end
                itemListeners = {}
            end,
        }
    elseif settings.event == 'remove' then
        listeners[1] = callbacks:onRemove(settings.collection, function(_, key)
            channel:confirm(key)
        end, options)
    else
        listeners[1] = callbacks:onAdd(settings.collection, function(child)
            if settings.mine ~= nil and child[settings.mine] ~= room.sessionId then
                return
            end
            channel:confirm()
        end, {immediate = false, owner = channel})
    end
    return listeners
end

return ConfirmOn
