-- The media library of the Audio Player plugin, which `require('audio-player')` uses: the tree of folders and items that the app describes with a root and the functions `children` and `search`, which cars, watches and the assistant browse. The library keeps every node it listed by its id, so a play that a car asks for by id finds its item, and answers the native part, which keeps its own copy to answer a car at once and asks for a folder it lacks while the engine holds without a window.
local haylen = require('haylen')
local signal = require('haylen.signal')

local Call = require('audio-player.call')

local Library = {}
Library.__index = Library

Library.kFields = {
    id = true,
    title = true,
    subtitle = true,
    artist = true,
    album = true,
    duration = true,
    artwork = true,
    artworkUrl = true,
    browsable = true,
    url = true,
    file = true,
    sound = true,
}

function Library.new(handle, items)
    return setmetatable({handle = handle, items = items, signal = signal.newSignal('audio-player.library'), nodes = {}, served = false}, Library)
end

-- Checks a node of the library, which names an item to play with `url`, `file` or `sound`, or a folder to browse without them. The `level` is the level of the call that the error names.
function Library.check(node, where, level)
    if type(node) ~= 'table' then
        error(string.format('%s must be a table of a folder or an item, not a %s.', where, type(node)), level + 1)
    end
    for key in pairs(node) do
        if not Library.kFields[key] then
            error('Unknown option "' .. tostring(key) .. '".', level + 1)
        end
    end
    if type(node.id) ~= 'string' or node.id == '' or type(node.title) ~= 'string' then
        error(string.format('%s needs the strings "id" and "title".', where), level + 1)
    end
    if node.browsable ~= nil and type(node.browsable) ~= 'boolean' then
        error(string.format('The option "browsable" of %s is a boolean.', where), level + 1)
    end
end

-- Whether the node plays, by the media it names.
function Library.playable(node)
    return node.url ~= nil or node.file ~= nil or node.sound ~= nil
end

-- Sets the source of the library, which ends with its owner or with the source that a later call sets, and returns the connection that ends it.
function Library:add(source, owner)
    self.signal:clear()
    self.source = source
    self.nodes = {[source.root.id] = source.root}
    self.connection = self.signal:connect(function() end, {owner = owner})
    if self.served then
        self.handle:send('setLibrary', {root = self:convert(source.root)})
    end
    return self.connection
end

function Library:active()
    return self.connection ~= nil and self.connection.connected
end

function Library:find(id)
    return self.nodes[id]
end

-- The node as the native part reads it, with the media of an item checked by `items` and marked for the player that plays it.
function Library:convert(node)
    local playable = Library.playable(node)
    local converted = {
        id = node.id,
        title = node.title,
        subtitle = node.subtitle,
        artist = node.artist,
        album = node.album,
        duration = node.duration,
        artworkUrl = node.artworkUrl,
        browsable = node.browsable == nil and not playable or node.browsable,
        playable = playable,
    }
    if node.artwork ~= nil then
        converted.artwork = self.items.bytes(node.artwork)
    end
    if playable then
        local media = self.items.media(node)
        converted.url, converted.file, converted.mixer = media.url, media.file, media.mixer
    end
    return converted
end

-- The item that a node plays, without the keys that only a node of the library has.
function Library.item(node)
    local item = {}
    for key, value in pairs(node) do
        if key ~= 'browsable' and key ~= 'subtitle' then
            item[key] = value
        end
    end
    return item
end

-- Runs `children` or `search` of the source, which returns a list or a promise of one, inside a coroutine, keeps and checks every node of its answer and returns them.
function Library:list(name, argument)
    if not self:active() then
        error({code = 'failed', message = 'The app has no library. Add one with "audioPlayer.addLibrary" first.'}, 0)
    end
    if not self.source[name] then
        error({code = 'failed', message = string.format('The library of the app has no "%s" function.', name)}, 0)
    end

    local answer = self.source[name](argument)
    if type(answer) == 'table' and type(answer.await) == 'function' then
        local message, failure
        answer, message, failure = answer:await()
        if not answer then
            error(failure or message, 0)
        end
    end
    if type(answer) ~= 'table' then
        error(string.format('The function "%s" of the library returns a list of nodes or a promise of one, not a %s.', name, type(answer)), 0)
    end

    for position, node in ipairs(answer) do
        Library.check(node, string.format('Node %d of the answer of "%s"', position, name), 1)
        self.nodes[node.id] = node
    end
    return answer
end

-- Answers a request of the native part for the children of a folder or for a search, with an empty list when no library is set or the source fails, whose message the log keeps.
function Library:answer(request)
    haylen.spawn(function()
        local nodes = {}
        if self:active() and (request.parent ~= nil or self.source.search) then
            local ok, answer = pcall(Library.list, self, request.parent and 'children' or 'search', request.parent or request.query)
            if ok then
                nodes = answer
            else
                print(string.format('The library of the app could not list "%s": %s', request.parent or request.query, Call.failureOf(answer).message))
            end
        end

        local converted = {}
        for position, node in ipairs(nodes) do
            converted[position] = self:convert(node)
        end
        self.handle:send('answerLibrary', {request = request.request, nodes = converted})
    end)
end

-- Tells cars that list the folder to read it again.
function Library:refresh(parent)
    if self.served then
        self.handle:send('refreshLibrary', {parent = parent})
    end
end

return Library
