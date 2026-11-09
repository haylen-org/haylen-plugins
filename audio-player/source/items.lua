-- The items of the Audio Player plugin, which `require('audio-player')` checks and hands to the player that plays them: the player of the platform, which streams remote items and files of the app with its own buffer and cache, or the mixer of the app, which plays the sounds of the package and every item where the platform has no player.
local bridge = require('haylen.bridge')
local storage = require('haylen.storage')

local Items = {}

Items.kFields = {
    id = true,
    title = true,
    artist = true,
    album = true,
    duration = true,
    artwork = true,
    artworkUrl = true,
    url = true,
    file = true,
    sound = true,
}
Items.kTexts = {'id', 'title', 'artist', 'album', 'artworkUrl', 'url', 'file', 'sound'}

-- What the native part of the platform plays itself, as its answer to `attach` tells: `player` for remote items, and `files` for the files of the app.
Items.capabilities = {player = false, files = false}

-- Checks one item of a call, whose function `name` the errors name at the level of its caller.
function Items.check(item, position, name, level)
    if type(item) ~= 'table' then
        error(string.format('Item %d of "%s" must be a table, not a %s.', position, name, type(item)), level + 1)
    end
    for key in pairs(item) do
        if not Items.kFields[key] then
            error('Unknown option "' .. tostring(key) .. '".', level + 1)
        end
    end
    for _, key in ipairs(Items.kTexts) do
        if item[key] ~= nil and type(item[key]) ~= 'string' then
            error(string.format('The option "%s" of item %d of "%s" must be a string.', key, position, name), level + 1)
        end
    end

    local media = (item.url and 1 or 0) + (item.file and 1 or 0) + (item.sound and 1 or 0)
    if media ~= 1 then
        error(string.format('Item %d of "%s" names exactly one of "url", "file" and "sound".', position, name), level + 1)
    end
    if item.url and not item.url:match('^https?://') then
        error(string.format('The "url" of item %d of "%s" is an "http" or "https" address.', position, name), level + 1)
    end
    if item.duration ~= nil and (type(item.duration) ~= 'number' or not (item.duration >= 0)) then
        error(string.format('The "duration" of item %d of "%s" is a number of seconds from 0.', position, name), level + 1)
    end
    if item.artworkUrl and not item.artworkUrl:match('^https?://') then
        error(string.format('The "artworkUrl" of item %d of "%s" is an "http" or "https" address.', position, name), level + 1)
    end
end

-- Checks a list of items and returns a copy of it, so a later change of the app's tables changes nothing that plays.
function Items.checkList(items, name, level)
    if type(items) ~= 'table' then
        error(string.format('The function "%s" takes a list of items, not a %s.', name, type(items)), level + 1)
    end

    local copy = {}
    for position, item in ipairs(items) do
        Items.check(item, position, name, level + 1)
        local entry = {}
        for key, value in pairs(item) do
            entry[key] = value
        end
        copy[position] = entry
    end
    return copy
end

-- Whether the mixer plays the item, which it does for a sound of the package and for what the platform does not play itself.
function Items.mixes(item)
    if item.sound then
        return true
    end
    if item.url then
        return not Items.capabilities.player
    end
    return not Items.capabilities.files
end

-- The player of a list, `'platform'` or `'mixer'`, which every item of one queue shares, since the player of the platform moves from one item to the next without a gap and the mixer plays only its own voices.
function Items.backend(items, name, level)
    local mixer = Items.mixes(items[1])
    for position = 2, #items do
        if Items.mixes(items[position]) ~= mixer then
            error(string.format('Item %d of "%s" plays through %s, while item 1 plays through %s. Give one queue the items of one player, as the README of the plugin tells.', position, name, mixer and 'the player of the platform' or 'the mixer', mixer and 'the mixer' or 'the player of the platform'), level + 1)
        end
    end
    return mixer and 'mixer' or 'platform'
end

function Items.bytes(artwork)
    if type(artwork) ~= 'string' then
        error('The option "artwork" must be the bytes of a PNG or JPEG image.', 3)
    end
    return bridge.bytes(artwork)
end

-- The media of an item as the native part reads it: the address of a remote item, the absolute path of a file of the app, or the mark of an item that the mixer plays.
function Items.media(item)
    if Items.mixes(item) then
        return {mixer = true}
    end
    if item.url then
        return {url = item.url}
    end
    return {file = storage.root() .. '/' .. item.file}
end

-- The item as the native part of the platform reads it, with the bytes of its artwork marked as bytes.
function Items.native(item)
    local media = Items.media(item)
    local converted = {
        id = item.id,
        title = item.title or '',
        artist = item.artist or '',
        album = item.album or '',
        duration = item.duration or 0,
        artworkUrl = item.artworkUrl,
        url = media.url,
        file = media.file,
    }
    if item.artwork ~= nil then
        converted.artwork = Items.bytes(item.artwork)
    end
    return converted
end

function Items.nativeList(items)
    local converted = {}
    for position, item in ipairs(items) do
        converted[position] = Items.native(item)
    end
    return converted
end

return Items
