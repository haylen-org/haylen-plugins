-- The media library of the sample, one album folder under the root, which Android Auto, Wear OS and the assistant browse, and the buttons that read it, play from it and change it as a car does.
local audioPlayer = require('audio-player')
local haylen = require('haylen')

local Tracks = require('tracks')

local LibraryPanel = haylen.class('LibraryPanel')

function LibraryPanel:init(sample)
    self.sample = sample
    self.tracks = {}
    for _, track in ipairs(Tracks.album()) do
        self:list(track)
    end
end

-- Lists a track in the album with the subtitle that a car shows under its title.
function LibraryPanel:list(track)
    track.subtitle = 'Track ' .. #self.tracks + 1
    table.insert(self.tracks, track)
end

function LibraryPanel:actions()
    return {
        {'List the album', function() self:read('Album', audioPlayer.childrenAsync('tides', {owner = self.sample})) end},
        {'Search for "dusk"', function() self:read('Search', audioPlayer.searchAsync('dusk', {owner = self.sample})) end},
        {'Play dusk from the album', function() self:play() end},
        {'Add a track to the album', function() self:addTrack() end},
    }
end

-- Adds the library for as long as the app runs.
function LibraryPanel:start()
    audioPlayer.addLibrary({
        root = {id = 'root', title = 'Haylen Audio Player', browsable = true},
        children = function(id) return self:children(id) end,
        search = function(query) return self:search(query) end,
    })
end

function LibraryPanel:children(id)
    if id == 'root' then
        return {{id = 'tides', title = 'Tides', subtitle = 'The island band', browsable = true, artwork = Tracks.artwork}}
    end
    return id == 'tides' and self.tracks or {}
end

function LibraryPanel:search(query)
    local found = {}
    for _, track in ipairs(self.tracks) do
        if string.find(string.lower(track.title), string.lower(query), 1, true) then
            table.insert(found, track)
        end
    end
    return found
end

-- Logs the titles of the nodes that the library answers.
function LibraryPanel:read(name, promise)
    haylen.spawn(function()
        local nodes, message = promise:await()
        if not nodes then
            return self.sample:log(string.format('%s: %s', name, message))
        end

        local titles = {}
        for index, node in ipairs(nodes) do
            titles[index] = node.title
        end
        self.sample:log(string.format('%s: %s.', name, table.concat(titles, ', ')))
    end, {owner = self.sample})
end

function LibraryPanel:play()
    self.sample:run('playFromLibrary', function() return audioPlayer.playFromLibraryAsync('tides', 'dusk', {owner = self.sample}) end)
end

-- Adds a track to the album once and tells the cars that list it to read it again.
function LibraryPanel:addTrack()
    if #self.tracks > 2 then
        return self.sample:log('The album has every track.')
    end
    self:list(Tracks.new('noon', 'Harbor at noon'))
    audioPlayer.refreshLibrary('tides')
    self.sample:log('The album has a new track.')
end

return LibraryPanel
