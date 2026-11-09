-- The sample of the Audio Player plugin: a queue of two tracks of the sample plays through the mixer and shows in the now-playing controls of the system with the artwork of the sample, the same tracks form the media library that cars and watches browse, and every event of the player and every command of the controls, of the media keys and of the buttons of headsets and remotes shows in the log. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons through the focus of the UI.
local assets = require('haylen.assets')
local audioPlayer = require('audio-player')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kRepeats = {off = 'all', all = 'one', one = 'off'}
Sample.kEvents = {'stateChanged', 'bufferingChanged', 'itemChanged', 'queueChanged', 'failed', 'command'}

function Sample.new()
    return setmetatable({lines = {}}, Sample)
end

-- The tracks of the sample, which the queue plays and the library lists.
function Sample:tracks()
    return {
        {id = 'dawn', title = 'Harbor at dawn', artist = 'The island band', album = 'Tides', sound = 'audio/harbor-loop.ogg', artwork = self.artwork},
        {id = 'dusk', title = 'Harbor at dusk', artist = 'The island band', album = 'Tides', sound = 'audio/harbor-loop.ogg', artwork = self.artwork},
    }
end

-- Writes a line at the end of the log, which keeps its last lines.
function Sample:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > Sample.kMaxLines then
        table.remove(self.lines, 1)
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Runs a call of the player and logs its failure, which the UI tests read.
function Sample:run(name, call)
    haylen.spawn(function()
        local done, message, failure = call():await()
        if not done then
            self:log(string.format('The call "%s" failed with the code "%s": %s', name, tostring(failure and failure.code), message))
        end
    end, {owner = self})
end

-- Writes each event of the player as one line, which the UI tests read.
function Sample:describe(event, payload)
    if event == 'stateChanged' then
        return string.format('State: %s.', payload.state)
    end
    if event == 'bufferingChanged' then
        return payload.buffering and 'Buffering.' or 'Buffered.'
    end
    if event == 'itemChanged' then
        return payload.item and string.format('Item %d: "%s".', payload.index, payload.item.title) or 'No item.'
    end
    if event == 'queueChanged' then
        return string.format('Queue of %d items.', payload.count)
    end
    if event == 'failed' then
        return string.format('Item %s failed with the code "%s": %s', tostring(payload.index), payload.code, payload.message)
    end
    local position = payload.position and string.format(' at %.1f seconds', payload.position) or ''
    return string.format('Command: %s%s.', payload.command, position)
end

function Sample:toggle()
    if audioPlayer.state().state == 'playing' then
        self:run('pause', audioPlayer.pauseAsync)
    else
        self:run('play', audioPlayer.playAsync)
    end
end

function Sample:cycleRepeat()
    local mode = Sample.kRepeats[audioPlayer.state()['repeat']]
    self:run('setRepeat', function() return audioPlayer.setRepeatAsync(mode) end)
    self:log(string.format('Repeat: %s.', mode))
end

function Sample:toggleShuffle()
    local shuffle = not audioPlayer.state().shuffle
    self:run('setShuffle', function() return audioPlayer.setShuffleAsync(shuffle) end)
    self:log(shuffle and 'Shuffle: on.' or 'Shuffle: off.')
end

-- Lists the tracks in the media library, one album folder under the root, which Android Auto, Wear OS and the assistant browse.
function Sample:addLibrary()
    local tracks = self:tracks()
    local root = {id = 'root', title = 'Haylen Audio Player', browsable = true}
    local album = {id = 'tides', title = 'Tides', subtitle = 'The island band', browsable = true, artwork = self.artwork}
    audioPlayer.addLibrary({
        root = root,
        children = function(id)
            if id == 'root' then
                return {album}
            end
            if id == 'tides' then
                return tracks
            end
            return {}
        end,
        search = function(query)
            local found = {}
            for _, track in ipairs(tracks) do
                if string.find(string.lower(track.title), string.lower(query), 1, true) then
                    table.insert(found, track)
                end
            end
            return found
        end,
    }, {owner = self})
end

function Sample:enter()
    self.artwork = assets.bytes('logo.png')

    local actions = {
        {'Play or pause', function() self:toggle() end},
        {'Previous', function() self:run('previous', audioPlayer.previousAsync) end},
        {'Next', function() self:run('next', audioPlayer.nextAsync) end},
        {'Repeat', function() self:cycleRepeat() end},
        {'Shuffle', function() self:toggleShuffle() end},
        {'Stop', function() self:run('stop', audioPlayer.stopAsync) end},
    }
    local buttons = {}
    for index, action in ipairs(actions) do
        buttons[index] = ui.button{id = 'action' .. index, text = action[1], onClick = action[2]}
    end

    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Audio Player on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{text = 'The queue plays and shows in the controls of the system. Use them, the media keys or the buttons of a headset, and each command shows here.', color = 'textMuted', wrap = true},
        ui.row{gap = 16, wrap = true, children = buttons},
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('action1', 'focus')

    for _, event in ipairs(Sample.kEvents) do
        audioPlayer.on(event, function(payload)
            self:log(self:describe(event, payload))
        end, {owner = self})
    end
    self:addLibrary()
    self:run('setQueue', function() return audioPlayer.setQueueAsync(self:tracks(), {owner = self}) end)
    self:log('The queue plays and shows in the controls of the system.')
end

-- Empties the queue, which also leaves the controls of the system, with a call that outlives the scene.
function Sample:exit()
    audioPlayer.setQueueAsync({})
    self.gui:unmount()
end

scene.push(Sample.new())
