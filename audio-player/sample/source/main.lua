-- The sample of the Audio Player plugin: a queue of two tracks of the sample plays through the mixer and shows in the now-playing controls of the system with the artwork of the sample, the same tracks form the media library that cars and watches browse, and every event of the player and every command of the controls, of the media keys and of the buttons of headsets and remotes shows in the log. A button plays a tone through the mixer under a file that the player of the platform plays, and logs how loud the mix is before, under and after it. On a watch, whose screen is small, the whole page scrolls with the crown, and the log tells of the ambient mode. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons through the focus of the UI.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local audioPlayer = require('audio-player')
local collections = require('haylen.collections')
local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kRepeats = {off = 'all', all = 'one', one = 'off'}
Sample.kEvents = {'stateChanged', 'bufferingChanged', 'itemChanged', 'queueChanged', 'failed', 'command'}

-- The shorter side of a window in points under which the whole page scrolls, such as the screen of a watch.
Sample.kSmallWindow = 300

-- The tones of the sample: a period of 100 samples repeats 441 times a second without a gap, low for the mixer and an octave higher for the file.
Sample.kToneRate = 44100
Sample.kTonePeriod = 100
Sample.kToneLevel = 0.2
Sample.kFile = 'tone.wav'
Sample.kFileSeconds = 30

-- The seconds that a change of the volume takes to settle, and the seconds of mix that a measure hears.
Sample.kSettle = 1
Sample.kMeasure = 0.5

-- The seconds that the player of the platform has to start the file.
Sample.kPatience = 10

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

-- Returns seconds of a sine tone as 16-bit samples, whose period holds `waves` waves.
function Sample.tone(waves, seconds)
    local samples = {}
    for index = 1, Sample.kTonePeriod do
        local wave = math.sin(2 * math.pi * waves * (index - 1) / Sample.kTonePeriod)
        samples[index] = string.pack('<i2', math.floor(wave * Sample.kToneLevel * 32767))
    end
    return string.rep(table.concat(samples), seconds * Sample.kToneRate // Sample.kTonePeriod)
end

-- Wraps 16-bit samples of one channel in a WAV file, which the player of every platform reads.
function Sample.wave(samples)
    local rate = Sample.kToneRate
    local format = string.pack('<c4I4I2I2I4I4I2I2', 'fmt ', 16, 1, 1, rate, rate * 2, 2, 16)
    local data = string.pack('<c4I4', 'data', #samples) .. samples
    return string.pack('<c4I4c4', 'RIFF', 4 + #format + #data, 'WAVE') .. format .. data
end

-- Returns the level of the mix over the next moment, the root of the mean of its squared samples.
function Sample:measure()
    local tap = audio.tapMaster({seconds = Sample.kMeasure * 2, owner = self})
    timer.waitAsync(Sample.kMeasure, {owner = self}):await()
    local buffer = collections.newFloatBuffer(math.max(tap.available * tap.channels, 1))
    local count = tap:read(buffer)
    tap:close()

    local sum = 0
    for index = 1, count do
        sum = sum + buffer[index] * buffer[index]
    end
    return math.sqrt(sum / math.max(count, 1))
end

-- Logs the level of the mix in percent of the level that it had alone.
function Sample:logLevel(alone)
    self:log(string.format('The mixer plays at %.0f percent.', 100 * self:measure() / alone))
end

-- Plays a tone through the mixer and a file of the storage through the player of the platform over it, so the log shows how the mixer yields to the player and comes back.
function Sample:playOverMixer()
    if self.overMixer then
        return
    end
    self.overMixer = true
    audioPlayer.setQueueAsync({}, {owner = self}):await()
    storage.writeText(Sample.kFile, Sample.wave(Sample.tone(2, Sample.kFileSeconds)))

    local sound = audio.newSound(Sample.tone(1, 1), {format = 'int16', sampleRate = Sample.kToneRate, channels = 1})
    self.toneVoice = audio.play(sound, {bus = 'music', loop = true})
    timer.waitAsync(Sample.kSettle, {owner = self}):await()
    local alone = self:measure()
    self:log('The mixer plays alone.')

    local set, message = audioPlayer.setQueueAsync({{title = 'Harbor bell', artist = 'The island band', file = Sample.kFile}}, {owner = self}):await()
    if not set then
        self:log(string.format('The file does not play: %s', message))
    elseif audioPlayer.state().player ~= 'platform' then
        self:log('The mixer plays the files of the app on this platform, so it yields to no other player.')
    elseif not self:waitForState('playing') then
        self:log('The player of the platform did not start the file.')
    else
        timer.waitAsync(Sample.kSettle, {owner = self}):await()
        self:logLevel(alone)
        audioPlayer.pauseAsync({owner = self}):await()
        self:waitForState('paused')
        timer.waitAsync(Sample.kSettle, {owner = self}):await()
        self:logLevel(alone)
    end

    self.toneVoice:stop()
    self.toneVoice = nil
    self.overMixer = false
    audioPlayer.setQueueAsync(self:tracks(), {play = false, owner = self}):await()
end

-- Waits until the player reports the state, which follows the answer of a call, and returns whether it did within the patience of the sample.
function Sample:waitForState(state)
    local waited = 0
    while audioPlayer.state().state ~= state do
        if waited >= Sample.kPatience then
            return false
        end
        timer.waitAsync(0.1, {owner = self}):await()
        waited = waited + 0.1
    end
    return true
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

-- The page of the sample: the buttons over a log that scrolls, or one page that scrolls whole in a small window.
function Sample:page(buttons)
    local title = ui.label{text = 'Audio Player on "' .. haylen.platform .. '"', font = 'title', wrap = true}
    local hint = ui.label{text = 'The queue plays and shows in the controls of the system. Use them, the media keys or the buttons of a headset, and each command shows here.', color = 'textMuted', wrap = true}
    local frame = window.frame()
    if math.min(frame.width, frame.height) < Sample.kSmallWindow then
        ui.setScaleMode('physical')
        return ui.scroll{id = 'log', grow = 1, ui.column{gap = 16, padding = 16, title, hint, ui.column{gap = 12, children = buttons}, ui.column{id = 'lines'}}}
    end
    return ui.column{gap = 24, padding = 32, title, hint, ui.row{gap = 16, wrap = true, children = buttons}, ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}}}
end

-- Logs when the system takes the audio from the app and gives it back, how the mixer yields and the ambient mode of a watch.
function Sample:watchSystem()
    events.on('audioInterrupted', function() self:log('The system took the audio.') end, {owner = self})
    events.on('audioResumed', function() self:log('The system gave the audio back.') end, {owner = self})
    events.on('audioSessionChanged', function(session) self:log(string.format('The mixer yields with "%s".', session.yield)) end, {owner = self})
    events.on('ambientChanged', function(ambient) self:log(ambient.active and 'Ambient mode: on.' or 'Ambient mode: off.') end, {owner = self})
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
        {'Play over the mixer', function() haylen.spawn(function() self:playOverMixer() end, {owner = self}) end},
    }
    local buttons = {}
    for index, action in ipairs(actions) do
        buttons[index] = ui.button{id = 'action' .. index, text = action[1], onClick = action[2]}
    end

    self.gui = ui.mount(ui.safeArea{self:page(buttons)}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('action1', 'focus')

    for _, event in ipairs(Sample.kEvents) do
        audioPlayer.on(event, function(payload)
            self:log(self:describe(event, payload))
        end, {owner = self})
    end
    self:watchSystem()
    self:addLibrary()

    -- A car that browses the library starts the app without a window, and picks itself what plays.
    local play = haylen.launchReason() ~= 'mediaBrowser'
    self:run('setQueue', function() return audioPlayer.setQueueAsync(self:tracks(), {play = play, owner = self}) end)
    self:log(play and 'The queue plays and shows in the controls of the system.' or 'The queue waits for the car.')
end

-- Stops the tone and empties the queue, which also leaves the controls of the system, with a call that outlives the scene.
function Sample:exit()
    if self.toneVoice then
        self.toneVoice:stop()
    end
    audioPlayer.setQueueAsync({})
end

scene.push(Sample.new())
