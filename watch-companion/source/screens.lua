-- Checks the screens and the summary that the app sends to the watch, and raises the sentence of the first mistake at the call of the app, so the native parts only send what the module checked.
local Screens = {}

Screens.kKinds = {text = true, button = true, toggle = true, gauge = true, image = true, link = true}
Screens.kKindNames = 'text, button, toggle, gauge, image and link'
Screens.kStyles = {title = true, body = true, caption = true}
Screens.kFields = {
    text = {kind = true, id = true, text = true, style = true},
    button = {kind = true, id = true, title = true, detail = true, image = true},
    toggle = {kind = true, id = true, title = true, on = true},
    gauge = {kind = true, id = true, title = true, text = true, value = true, min = true, max = true},
    image = {kind = true, id = true, image = true, description = true},
    link = {kind = true, id = true, title = true, detail = true, screen = true},
}
Screens.kScreenFields = {id = true, title = true, items = true}
Screens.kSummaryFields = {title = true, text = true, value = true, min = true, max = true}

-- Raises the sentence of a mistake without a place, which the module raises again at the call of the app.
function Screens.fail(message)
    error(message, 0)
end

-- Starts a sentence with the name of a value, such as `item 2 of screen "home"`.
function Screens.capitalize(what)
    return what:sub(1, 1):upper() .. what:sub(2)
end

function Screens.checkKeys(value, known, what)
    for key in pairs(value) do
        if not known[key] then
            Screens.fail(string.format('%s has no field "%s".', Screens.capitalize(what), tostring(key)))
        end
    end
end

function Screens.checkText(value, field, what, optional)
    if value == nil and optional then
        return
    end
    if type(value) ~= 'string' or value == '' then
        Screens.fail(string.format('The field "%s" of %s is a text that is not empty.', field, what))
    end
end

function Screens.checkNumber(value, field, what)
    if type(value) ~= 'number' or value ~= value or value == math.huge or value == -math.huge then
        Screens.fail(string.format('The field "%s" of %s is a finite number.', field, what))
    end
end

-- Checks a value from `min` to `max`, whose range defaults to 0 to 1, and returns the range.
function Screens.checkRange(value, what)
    local min = value.min or 0
    local max = value.max or 1
    Screens.checkNumber(value.value, 'value', what)
    Screens.checkNumber(min, 'min', what)
    Screens.checkNumber(max, 'max', what)
    if min >= max then
        Screens.fail(string.format('The field "min" of %s is below its field "max".', what))
    end
    if value.value < min or value.value > max then
        Screens.fail(string.format('The field "value" of %s lies from its field "min" to its field "max".', what))
    end
    return min, max
end

-- Checks one item of a screen and returns the copy that crosses the bridge.
function Screens.checkItem(item, what, paths)
    if type(item) ~= 'table' then
        Screens.fail(string.format('%s is a table, not a %s.', Screens.capitalize(what), type(item)))
    end
    if not Screens.kKinds[item.kind] then
        Screens.fail(string.format('The field "kind" of %s is one of %s, not %s.', what, Screens.kKindNames, tostring(item.kind)))
    end
    Screens.checkKeys(item, Screens.kFields[item.kind], what)
    Screens.checkText(item.id, 'id', what)

    local copy = {kind = item.kind, id = item.id}
    if item.kind == 'text' then
        Screens.checkText(item.text, 'text', what)
        if item.style ~= nil and not Screens.kStyles[item.style] then
            Screens.fail(string.format('The field "style" of %s is title, body or caption, not %s.', what, tostring(item.style)))
        end
        copy.text = item.text
        copy.style = item.style or 'body'
    elseif item.kind == 'button' then
        Screens.checkText(item.title, 'title', what)
        Screens.checkText(item.detail, 'detail', what, true)
        Screens.checkText(item.image, 'image', what, true)
        copy.title, copy.detail, copy.image = item.title, item.detail, item.image
    elseif item.kind == 'toggle' then
        Screens.checkText(item.title, 'title', what)
        if type(item.on) ~= 'boolean' then
            Screens.fail(string.format('The field "on" of %s is a boolean.', what))
        end
        copy.title, copy.on = item.title, item.on
    elseif item.kind == 'gauge' then
        Screens.checkText(item.title, 'title', what)
        Screens.checkText(item.text, 'text', what, true)
        copy.title, copy.text, copy.value = item.title, item.text, item.value
        copy.min, copy.max = Screens.checkRange(item, what)
    elseif item.kind == 'image' then
        Screens.checkText(item.image, 'image', what)
        Screens.checkText(item.description, 'description', what)
        copy.image, copy.description = item.image, item.description
    else
        Screens.checkText(item.title, 'title', what)
        Screens.checkText(item.detail, 'detail', what, true)
        Screens.checkText(item.screen, 'screen', what)
        copy.title, copy.detail, copy.screen = item.title, item.detail, item.screen
    end
    if copy.image then
        paths[copy.image] = true
    end
    return copy
end

-- Checks the screens of the watch and returns the copy that crosses the bridge with the set of the image paths that they name.
function Screens.check(screens)
    if type(screens) ~= 'table' or #screens == 0 then
        Screens.fail('The screens of the watch are a list with one screen at least.')
    end

    local copies, ids, paths = {}, {}, {}
    for index, screen in ipairs(screens) do
        local what = string.format('screen %d', index)
        if type(screen) ~= 'table' then
            Screens.fail(string.format('%s is a table, not a %s.', Screens.capitalize(what), type(screen)))
        end
        Screens.checkKeys(screen, Screens.kScreenFields, 'the ' .. what)
        Screens.checkText(screen.id, 'id', what)
        Screens.checkText(screen.title, 'title', what, true)
        if ids[screen.id] then
            Screens.fail(string.format('Two screens have the id "%s".', screen.id))
        end
        ids[screen.id] = true
        if type(screen.items) ~= 'table' then
            Screens.fail(string.format('The field "items" of %s is a list.', what))
        end

        local items, itemIds = {}, {}
        for position, item in ipairs(screen.items) do
            local copy = Screens.checkItem(item, string.format('item %d of screen "%s"', position, screen.id), paths)
            if itemIds[copy.id] then
                Screens.fail(string.format('Two items of screen "%s" have the id "%s".', screen.id, copy.id))
            end
            itemIds[copy.id] = true
            items[position] = copy
        end
        copies[index] = {id = screen.id, title = screen.title, items = items}
    end

    for _, screen in ipairs(copies) do
        for _, item in ipairs(screen.items) do
            if item.kind == 'link' and not ids[item.screen] then
                Screens.fail(string.format('The link "%s" of screen "%s" opens the screen "%s", which the screens do not hold.', item.id, screen.id, item.screen))
            end
        end
    end
    return copies, paths
end

-- Checks the summary of the complications and the tile and returns the copy that crosses the bridge.
function Screens.checkSummary(summary)
    local what = 'the summary'
    if type(summary) ~= 'table' then
        Screens.fail(string.format('The summary is a table, not a %s.', type(summary)))
    end
    Screens.checkKeys(summary, Screens.kSummaryFields, what)
    Screens.checkText(summary.title, 'title', what)
    Screens.checkText(summary.text, 'text', what)
    local copy = {title = summary.title, text = summary.text}
    if summary.value ~= nil then
        copy.value = summary.value
        copy.min, copy.max = Screens.checkRange(summary, what)
    end
    return copy
end

return Screens
