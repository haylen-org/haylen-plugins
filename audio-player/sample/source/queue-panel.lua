-- The queue on the screen of the sample: the current item with its time, a button for each item that plays it, and the buttons that change the queue and how it plays.
local audioPlayer = require('audio-player')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Tracks = require('tracks')

local QueuePanel = haylen.class('QueuePanel')

QueuePanel.kSeek = 3
QueuePanel.kRates = {[0.5] = 1, [1] = 1.5, [1.5] = 2, [2] = 0.5}
QueuePanel.kYields = {duck = 'pause', pause = 'none', none = 'duck'}
QueuePanel.kBuses = {music = 'ambience', ambience = 'music'}

-- The module starts with these, and tells neither of them back.
function QueuePanel:init(sample)
    self.sample = sample
    self.yield = 'duck'
    self.bus = 'music'
end

function QueuePanel:actions()
    return {
        {'Add a track', function() self:add() end},
        {'Move the first track to the end', function() self:moveFirst() end},
        {'Remove the last track', function() self:removeLast() end},
        {'Back 3 seconds', function() self:seek(-QueuePanel.kSeek) end},
        {'Forward 3 seconds', function() self:seek(QueuePanel.kSeek) end},
        {'Speed', function() self:cycleRate() end},
        {'Bus', function() self:cycleBus() end},
        {'Yield', function() self:cycleYield() end},
    }
end

function QueuePanel:view()
    return ui.column{gap = 12, alignItems = 'stretch',
        ui.label{id = 'current', text = 'Nothing plays.', font = 'heading', wrap = true},
        ui.label{id = 'time', text = '', color = 'textMuted', wrap = true},
        ui.column{id = 'queue', gap = 8, alignItems = 'stretch'},
    }
end

-- Follows the events that change what the panel shows, for the life of the scene.
function QueuePanel:start()
    for _, event in ipairs({'stateChanged', 'itemChanged', 'queueChanged'}) do
        audioPlayer.on(event, function() self:showQueue() end, {owner = self.sample})
    end
    audioPlayer.on('progress', function() self:showTime() end, {owner = self.sample})
    self:showQueue()
end

-- Shows the items as buttons, the current one checked, whose press plays that item. Each keeps its id by its place, so the focus stays while the queue changes.
function QueuePanel:showQueue()
    local current = audioPlayer.state().index
    local rows = {}
    for index, item in ipairs(audioPlayer.queue()) do
        rows[index] = ui.button{id = 'item' .. index, text = string.format('%d. %s', index, item.title), justify = 'start', checked = index == current, onClick = function() self:skipTo(index) end}
    end
    self.sample.gui:replaceChildren('queue', rows)
    self:showTime()
end

function QueuePanel:showTime()
    local state = audioPlayer.state()
    self.sample.gui:set('current', {text = state.item and state.item.title or 'Nothing plays.'})
    self.sample.gui:set('time', {text = string.format('%.0f of %.0f seconds at speed %g', state.position, state.duration, state.rate)})
end

function QueuePanel:add()
    self.sample:run('add', function() return audioPlayer.addAsync({Tracks.new('noon', 'Harbor at noon')}, {owner = self.sample}) end)
end

function QueuePanel:moveFirst()
    local count = audioPlayer.state().count
    if count < 2 then
        return self.sample:log('The queue needs two tracks to move one.')
    end
    self.sample:run('move', function() return audioPlayer.moveAsync(1, count, {owner = self.sample}) end)
end

function QueuePanel:removeLast()
    local count = audioPlayer.state().count
    if count == 0 then
        return self.sample:log('The queue has no track to remove.')
    end
    self.sample:run('remove', function() return audioPlayer.removeAsync(count, {owner = self.sample}) end)
end

function QueuePanel:skipTo(index)
    self.sample:run('skipTo', function() return audioPlayer.skipToAsync(index, {owner = self.sample}) end)
end

-- A stopped item tells no length until it plays again.
function QueuePanel:seek(seconds)
    local state = audioPlayer.state()
    local position = math.max(0, state.position + seconds)
    if state.duration > 0 then
        position = math.min(position, state.duration)
    end
    self.sample:run('seek', function() return audioPlayer.seekAsync(position, {owner = self.sample}) end)
    self.sample:log(string.format('Seek: %.0f seconds.', position))
end

function QueuePanel:cycleRate()
    local rate = QueuePanel.kRates[audioPlayer.state().rate] or 1
    self.sample:run('setRate', function() return audioPlayer.setRateAsync(rate, {owner = self.sample}) end)
    self.sample:log(string.format('Speed: %g.', rate))
end

function QueuePanel:cycleBus()
    self.bus = QueuePanel.kBuses[self.bus]
    audioPlayer.setBus(self.bus)
    self.sample:log(string.format('Bus: %s.', self.bus))
end

-- The mixer yields only while the player of the platform plays, as the button "Play over the mixer" shows.
function QueuePanel:cycleYield()
    self.yield = QueuePanel.kYields[self.yield]
    audioPlayer.setYield(self.yield)
    self.sample:log(string.format('Yield: %s.', self.yield))
end

return QueuePanel
