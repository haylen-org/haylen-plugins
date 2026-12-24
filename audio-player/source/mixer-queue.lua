-- The queue of the Audio Player plugin that plays through the mixer of the app, which `require('audio-player')` uses for the items that name a `sound`, and for every item where the platform has no player of its own, such as on Linux. Each item streams: a sound of the package through `assets.loadAsync`, a remote item through `audio.openStreamAsync` and a file of the storage of the app through `audio.newSound`. The queue loads the next item while the current one ends, and starts it in the frame after the current voice ended.
local async = require('async')
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local events = require('haylen.events')
local haylen = require('haylen')
local storage = require('haylen.storage')
local timer = require('haylen.timer')

local MixerQueue = {}
MixerQueue.__index = MixerQueue

-- The seconds before the end of an item when the next item starts to load, and the seconds between two reports of the progress.
MixerQueue.kPreload = 10
MixerQueue.kProgressInterval = 0.5

-- A press of previous within these seconds of the start of an item goes to the item before it, and later starts the item again, as the players of every platform do.
MixerQueue.kRestartWindow = 3

-- Makes the queue of an owner, which ends its timer and its listener. The function `report(event, payload)` hears the events `status`, `progress` and `failed` of the queue in the shape that the native parts send them, with indexes that count from 1.
function MixerQueue.new(owner, report)
    local self = setmetatable({
        owner = owner,
        report = report,
        items = {},
        order = {},
        slot = 0,
        state = 'idle',
        buffering = false,
        rate = 1,
        repeatMode = 'off',
        shuffle = false,
        bus = 'music',
        voice = nil,
        sound = nil,
        preloaded = nil,
        generation = 0,
        progressTime = 0,
    }, MixerQueue)

    timer.every(0, function() self:tick() end, {owner = owner, processMode = 'always', unscaled = true})
    events.on('audioBuffering', function(event) self:hearBuffering(event) end, {owner = owner})
    return self
end

-- Loads the sound of an item and returns its promise. A file of the storage arrives whole and streams from memory, since the mixer reads no file outside the package.
function MixerQueue.load(item)
    if item.sound then
        return assets.loadAsync(item.sound, 'sound', {stream = true})
    end
    if item.url then
        return audio.openStreamAsync(item.url)
    end

    return async.promise(function()
        local bytes, message, failure = storage.readTextAsync(item.file):await()
        if not bytes then
            error(failure or message, 0)
        end
        return audio.newSound(bytes, {stream = true})
    end)
end

-- Moves the item that plays to the bus, which the items after it play on too.
function MixerQueue:setBus(bus)
    if self.voice and self.voice.active then
        self.voice.bus = bus
    end
    self.bus = bus
end

function MixerQueue:current()
    local index = self.order[self.slot]
    return index, index and self.items[index]
end

function MixerQueue:status()
    local index = self.order[self.slot]
    return {
        state = self.state,
        buffering = self.buffering,
        index = index,
        position = self:position(),
        duration = self:duration(),
        rate = self.rate,
        ['repeat'] = self.repeatMode,
        shuffle = self.shuffle,
    }
end

function MixerQueue:position()
    if self.voice and self.voice.active and self.sound and self.sound.seekable then
        return self.voice.cursor
    end
    return self.startPosition or 0
end

-- A live source tells no length, so the item may tell it, and `0` stands for a length that nobody knows.
function MixerQueue:duration()
    if self.sound and self.sound.seekable and self.sound.duration > 0 then
        return self.sound.duration
    end
    local _, item = self:current()
    return item and item.duration or 0
end

function MixerQueue:tell()
    self.report('status', self:status())
end

-- The play order lists the indexes of the items, the current one first once the queue shuffles, so a shuffle never repeats the item that plays.
function MixerQueue:arrange(first)
    local order = {}
    for index = 1, #self.items do
        order[index] = index
    end
    if self.shuffle then
        for index = #order, 2, -1 do
            local other = math.random(index)
            order[index], order[other] = order[other], order[index]
        end
        for slot, index in ipairs(order) do
            if index == first then
                order[slot], order[1] = order[1], order[slot]
                break
            end
        end
    end
    self.order = order
    self.preloaded = nil

    for slot, index in ipairs(order) do
        if index == first then
            return slot
        end
    end
    return 0
end

-- Plays a list of its own, since the module changes its list by itself.
function MixerQueue:setQueue(items, index, position, play)
    self.items = table.move(items, 1, #items, 1, {})
    self.slot = self:arrange(index)
    self:start(position, play)
end

-- Items added while the queue shuffles join the order at random places after the current item.
function MixerQueue:add(items, index)
    local count = #items
    for offset, item in ipairs(items) do
        table.insert(self.items, index + offset - 1, item)
    end

    local current = self.order[self.slot]
    if not self.shuffle then
        self.slot = self:arrange(current and (current >= index and current + count or current))
        return self:tell()
    end

    for slot, value in ipairs(self.order) do
        if value >= index then
            self.order[slot] = value + count
        end
    end
    for offset = 0, count - 1 do
        table.insert(self.order, math.random(self.slot + 1, #self.order + 1), index + offset)
    end
    self.preloaded = nil
    self:tell()
end

-- Removing the current item plays the item that takes its place in the order, in the state the queue had.
function MixerQueue:remove(index)
    local current = self.order[self.slot]
    table.remove(self.items, index)

    local order = {}
    for _, value in ipairs(self.order) do
        if value ~= index then
            table.insert(order, value > index and value - 1 or value)
        end
    end
    self.order = order
    self.preloaded = nil

    if current ~= index then
        for slot, value in ipairs(order) do
            if value == (current > index and current - 1 or current) then
                self.slot = slot
            end
        end
        return self:tell()
    end

    if #order == 0 then
        return self:clear()
    end
    self.slot = math.min(self.slot, #order)
    self:start(0, self.state == 'playing')
end

function MixerQueue:move(from, to)
    local item = table.remove(self.items, from)
    table.insert(self.items, to, item)

    for slot, value in ipairs(self.order) do
        self.order[slot] = MixerQueue.shift(value, from, to)
    end
    if not self.shuffle then
        self.slot = self:arrange(self.order[self.slot])
    end
    self.preloaded = nil
    self:tell()
end

-- Returns where the index of an item lands once the item at `from` moved to `to`.
function MixerQueue.shift(value, from, to)
    if value == from then
        return to
    end
    if from < to and value > from and value <= to then
        return value - 1
    end
    if to < from and value >= to and value < from then
        return value + 1
    end
    return value
end

function MixerQueue:clear()
    self.generation = self.generation + 1
    if self.voice then
        self.voice:stop()
    end
    self.items, self.order, self.slot = {}, {}, 0
    self.voice, self.sound, self.preloaded = nil, nil, nil
    self.state, self.buffering, self.startPosition = 'idle', false, 0
    self:tell()
end

-- Starts the current item at the position, after its sound loaded, unless another start came first.
function MixerQueue:start(position, play)
    self.generation = self.generation + 1
    local generation = self.generation
    if self.voice then
        self.voice:stop()
    end
    self.voice, self.sound = nil, nil
    self.startPosition = position
    self.state = play and 'playing' or 'paused'

    local index, item = self:current()
    if not item then
        self.state = 'idle'
        return self:tell()
    end

    local preloaded = self.preloaded
    self.preloaded = nil
    if preloaded and preloaded.slot == self.slot and preloaded.sound then
        return self:begin(preloaded.sound, position, play)
    end

    self.buffering = true
    self:tell()
    haylen.spawn(function()
        local sound, message, failure = MixerQueue.load(item):await()
        if generation ~= self.generation then
            return
        end
        self.buffering = false
        if not sound then
            self.state = 'paused'
            self.report('failed', {index = index, code = failure and failure.code or 'failed', message = message})
            return self:tell()
        end
        self:begin(sound, self.startPosition, self.state == 'playing')
    end, {owner = self.owner})
end

-- A live source plays from where it is now, so it takes no start position.
function MixerQueue:begin(sound, position, play)
    self.sound = sound
    local options = {bus = self.bus, priority = 255, processMode = 'always', pitch = self.rate}
    if sound.seekable and position > 0 then
        options.startAt = math.min(position, sound.duration)
    end
    self.voice = audio.play(sound, options)
    if not play then
        self.voice:pause()
    end
    self.state = play and 'playing' or 'paused'
    self.buffering = false
    self.progressTime = 0
    self:tell()
end

function MixerQueue:play()
    if self.state == 'ended' then
        self.slot = 1
        return self:start(0, true)
    end
    if self.state == 'paused' and not self.voice and not self.buffering then
        return self:start(self.startPosition, true)
    end
    if self.state ~= 'paused' then
        return
    end
    self.state = 'playing'
    if self.voice then
        self.voice:resume()
    end
    self:tell()
end

function MixerQueue:pause()
    if self.state ~= 'playing' then
        return
    end
    self.state = 'paused'
    if self.voice then
        self.voice:pause()
    end
    self:tell()
end

-- A stop keeps the queue and goes back to the start of the current item, which a play starts again.
function MixerQueue:stop()
    if self.slot == 0 then
        return
    end
    self.generation = self.generation + 1
    if self.voice then
        self.voice:stop()
    end
    self.voice, self.sound = nil, nil
    self.state, self.buffering, self.startPosition = 'paused', false, 0
    self:tell()
end

function MixerQueue:seek(position)
    if self.voice and self.voice.active and self.sound.seekable then
        self.voice.cursor = position
    elseif self.voice == nil then
        self.startPosition = position
    end
    self:tell()
end

function MixerQueue:skipTo(index, position)
    for slot, value in ipairs(self.order) do
        if value == index then
            self.slot = slot
        end
    end
    self:start(position, self.state ~= 'paused' and self.state ~= 'idle')
end

-- Returns the slot after the current one, or `nil` at the end of a queue that does not repeat.
function MixerQueue:following()
    if self.slot < #self.order then
        return self.slot + 1
    end
    if self.repeatMode == 'all' and #self.order > 0 then
        return 1
    end
    return nil
end

function MixerQueue:next()
    local slot = self:following()
    if not slot then
        return
    end
    if slot == 1 and self.shuffle then
        self:arrange(nil)
    end
    self.slot = slot
    self:start(0, self.state ~= 'paused')
end

function MixerQueue:previous()
    if self:position() > MixerQueue.kRestartWindow or (self.slot <= 1 and self.repeatMode ~= 'all') then
        return self:seek(0)
    end
    self.slot = self.slot > 1 and self.slot - 1 or #self.order
    self:start(0, self.state ~= 'paused')
end

-- The mixer plays faster by raising the pitch with the speed, as `voice.pitch` does.
function MixerQueue:setRate(rate)
    self.rate = rate
    if self.voice then
        self.voice.pitch = rate
    end
    self:tell()
end

function MixerQueue:setRepeat(mode)
    self.repeatMode = mode
    self.preloaded = nil
    self:tell()
end

function MixerQueue:setShuffle(shuffle)
    if self.shuffle == shuffle then
        return
    end
    self.shuffle = shuffle
    self.slot = self:arrange(self.order[self.slot])
    self:tell()
end

-- The item that follows a finished one: the same item again for `repeat` `'one'`, the next item, or the end of the queue.
function MixerQueue:finish()
    if self.repeatMode == 'one' then
        return self:start(0, true)
    end

    local slot = self:following()
    if not slot then
        self.voice, self.sound = nil, nil
        self.state, self.startPosition = 'ended', 0
        return self:tell()
    end
    if slot == 1 and self.shuffle then
        self:arrange(nil)
    end
    self.slot = slot
    self:start(0, true)
end

function MixerQueue:preload()
    if self.repeatMode == 'one' then
        return
    end

    local slot = self:following()
    if not slot or (self.preloaded and self.preloaded.slot == slot) then
        return
    end

    local preloaded = {slot = slot}
    self.preloaded = preloaded
    haylen.spawn(function()
        local sound = MixerQueue.load(self.items[self.order[slot]]):await()
        if self.preloaded == preloaded then
            preloaded.sound = sound
        end
    end, {owner = self.owner})
end

-- Moves the queue on in every frame: the next item once the voice ended, its load near the end of the voice and the progress twice a second.
function MixerQueue:tick()
    if self.state ~= 'playing' or not self.voice then
        return
    end
    if not self.voice.active then
        return self:finish()
    end

    local duration = self:duration()
    if self.sound.seekable and duration > 0 and duration - self.voice.cursor < MixerQueue.kPreload then
        self:preload()
    end

    self.progressTime = self.progressTime - haylen.unscaledDelta()
    if self.progressTime <= 0 then
        self.progressTime = MixerQueue.kProgressInterval
        self.report('progress', {position = self:position(), duration = duration, buffered = duration})
    end
end

function MixerQueue:hearBuffering(event)
    if not self.voice or event.voice ~= self.voice.id or self.buffering == event.buffering then
        return
    end
    self.buffering = event.buffering
    self:tell()
end

return MixerQueue
