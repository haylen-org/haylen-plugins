-- Lua API of the Audio Player plugin, which an app loads with `require('audio-player')`. It plays one queue of items for the whole process: remote items and files of the app through the player of the platform, which streams, buffers, caches and moves to the next item without a gap and without the engine, and the sounds of the package through the mixer of the app. Both show in the now playing controls of the system, whose commands reach the app as the event `command`, and the media library of the app reaches cars, watches and the assistant.
local audio = require('haylen.audio')
local bridge = require('haylen.bridge')
local events = require('haylen.events')
local haylen = require('haylen')
local signal = require('haylen.signal')

local Call = require('audio-player.call')
local Items = require('audio-player.items')
local Library = require('audio-player.library')
local MixerQueue = require('audio-player.mixer-queue')

local handle = bridge.plugin('audio-player')
local audioPlayer = {}

-- The state of the module, which also owns the listeners and timers of the module for the life of the Lua state of the app.
local Player = {
    backend = 'none',
    items = {},
    status = {state = 'idle', buffering = false, position = 0, duration = 0, buffered = 0, rate = 1, ['repeat'] = 'off', shuffle = false},
    yield = 'duck',
    waiting = false,
    signals = {},
}

Player.kEvents = {'stateChanged', 'bufferingChanged', 'itemChanged', 'queueChanged', 'progress', 'failed', 'command'}
Player.kRepeats = {off = true, one = true, all = true}
Player.kYields = {none = true, duck = true, pause = true}
Player.kCallOptions = {owner = true, cancel = true}

-- The player of the platform plays remote items everywhere but Linux, and the files of the app everywhere but Linux and the web, whose page reaches no file of the storage.
Items.capabilities.player = handle.native and haylen.platform ~= 'linux'
Items.capabilities.files = Items.capabilities.player and haylen.platform ~= 'web'

for _, name in ipairs(Player.kEvents) do
    Player.signals[name] = signal.newSignal('audio-player.' .. name)
end

-- Checks the options of a call, which take `owner` and `cancel` besides the keys that `known` names.
function Player.options(options, name, known)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not Player.kCallOptions[key] and not (known and known[key]) then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

function Player.callOptions(options)
    return {owner = options.owner, cancel = options.cancel}
end

-- Sends a command of the queue to the player that plays it, or answers at once while no queue was set. A change of the mixer queue is a call whose promise settles at once.
function Player.command(name, payload, options, change)
    if Player.backend == 'platform' then
        return handle:callAsync(name, payload or {}, Player.callOptions(options))
    end
    return Call.start(options, function()
        if Player.backend == 'mixer' then
            change(Player.mixer)
        end
        return true
    end)
end

-- Changes a setting of the queue, `rate`, `repeat` or `shuffle`, which the module keeps while no queue was set, so the first queue takes it.
function Player.set(name, setting, value, options, change)
    if Player.backend == 'none' then
        Player.status[setting] = value
    end
    return Player.command(name, {[setting] = value}, options, change)
end

function Player.emit(name, payload)
    Player.signals[name]:emit(payload)
end

function Player.checkIndex(index, count, name, level)
    if math.type(index) ~= 'integer' or index < 1 or index > count then
        error(string.format('The function "%s" takes an index from 1 to %d, not %s.', name, count, tostring(index)), level + 1)
    end
end

function Player.checkPosition(position, name, level)
    if type(position) ~= 'number' or not (position >= 0) or position == math.huge then
        error(string.format('The function "%s" takes a position of seconds from 0, not %s.', name, tostring(position)), level + 1)
    end
end

-- Holds the audio session while the queue plays or waits for the end of an interruption, so the app keeps playing in the background and never ends the interruption by itself, and makes the mixer yield to the player of the platform as `audioPlayer.setYield` asks. The new request joins the session before the one it replaces leaves, so the app never gives the audio up in between.
function Player.updateSession()
    local active = Player.status.state == 'playing' or Player.waiting
    local yield = Player.backend == 'platform' and Player.yield or 'none'
    if active == (Player.request ~= nil) and (not active or Player.requestYield == yield) then
        return
    end

    local previous = Player.request
    Player.request = active and audio.addSessionRequest({category = 'playback', yield = yield}, {owner = Player}) or nil
    Player.requestYield = yield
    if previous then
        previous:disconnect()
    end
end

-- Takes a status of the player that plays the queue, whose index counts from 1, and tells the app what changed. Another item may take the index of the one before, such as after a removal of the current item.
function Player.apply(status)
    local previous = Player.status
    local item = status.index and Player.items[status.index]
    local started = status.state == 'playing' and previous.state ~= 'playing'
    local itemChanged = status.index ~= previous.index or item ~= Player.currentItem
    Player.currentItem = item
    status.buffered = status.buffered or previous.buffered
    Player.status = status
    Player.updateSession()

    if status.state ~= previous.state then
        Player.emit('stateChanged', {state = status.state})
    end
    if status.buffering ~= previous.buffering then
        Player.emit('bufferingChanged', {buffering = status.buffering})
    end
    if itemChanged then
        Player.emit('itemChanged', {index = status.index, item = item})
    end
    if Player.backend == 'mixer' then
        Player.showMixer(itemChanged)
    end
    if started and audio.interrupted() then
        Player.askForSound()
    end
end

-- Shows what the mixer plays in the controls of the system, with the item only when it changed, since the native part keeps it.
function Player.showMixer(itemChanged)
    if not handle.native then
        return
    end

    local status = Player.status
    local index = status.index
    local payload = {
        state = status.state,
        index = index and index - 1 or -1,
        count = #Player.items,
        position = status.position,
        duration = status.duration,
        rate = status.rate,
        ['repeat'] = status['repeat'],
        shuffle = status.shuffle,
    }
    if itemChanged and index then
        payload.item = Items.native(Player.items[index])
    end
    handle:send('showMixer', payload)
end

-- Hears the status of the player of the platform, whose index counts from 0 and is -1 without an item.
function Player.hearNativeStatus(status)
    if Player.backend ~= 'platform' then
        return
    end
    status.index = status.index >= 0 and status.index + 1 or nil
    Player.apply(status)
end

function Player.hearProgress(progress)
    Player.status.position = progress.position
    Player.status.duration = progress.duration
    Player.status.buffered = progress.buffered
    Player.emit('progress', progress)
end

function Player.hearFailed(failure)
    failure.index = failure.index >= 0 and failure.index + 1 or nil
    Player.emit('failed', failure)
end

-- Hears what the mixer queue reports, in the shape of the native events.
function Player.hearMixer(event, payload)
    if Player.backend ~= 'mixer' then
        return
    end
    if event == 'status' then
        return Player.apply(payload)
    end
    if event == 'progress' then
        return Player.hearProgress(payload)
    end
    Player.emit('failed', payload)
end

-- A car or another controller of Android set the queue from the library, which the player of the platform plays: the module keeps the items of its nodes.
function Player.hearQueue(queue)
    local items = {}
    for position, entry in ipairs(queue.items) do
        local node = Player.library:find(entry.id)
        items[position] = node and Library.item(node) or {id = entry.id, title = entry.title, artist = entry.artist, album = entry.album, url = entry.url}
    end
    Player.useBackend('platform')
    Player.items = items
    Player.emit('queueChanged', {count = #items})
end

-- Plays the commands of the controls of the system while the mixer plays the queue, since the player of the platform plays them itself, and tells the app every command.
function Player.hearCommand(command)
    if command.command == 'pause' or command.command == 'stop' then
        Player.stopWaiting()
    end
    if Player.backend == 'mixer' then
        Player.playCommand(command)
    elseif command.command == 'playFromLibrary' then
        Player.playFromLibrary(command)
    end
    Player.emit('command', command)
end

function Player.playCommand(command)
    local mixer = Player.mixer
    local name = command.command
    if name == 'play' then
        mixer:play()
    elseif name == 'pause' then
        mixer:pause()
    elseif name == 'togglePlayPause' then
        if mixer.state == 'playing' then
            mixer:pause()
        else
            mixer:play()
        end
    elseif name == 'stop' then
        mixer:stop()
    elseif name == 'next' then
        mixer:next()
    elseif name == 'previous' then
        mixer:previous()
    elseif name == 'seek' then
        mixer:seek(command.position)
    elseif name == 'skipTo' then
        mixer:skipTo(command.index + 1, command.position or 0)
    elseif name == 'setRate' then
        mixer:setRate(command.rate)
    elseif name == 'setRepeat' then
        mixer:setRepeat(command['repeat'])
    elseif name == 'setShuffle' then
        mixer:setShuffle(command.shuffle)
    elseif name == 'playFromLibrary' then
        Player.playFromLibrary(command)
    end
end

-- A controller asked to play items of the library that the mixer plays, by their ids, from the item at `index`.
function Player.playFromLibrary(command)
    local items = {}
    for position, id in ipairs(command.ids) do
        local node = Player.library:find(id)
        if not node or not Library.playable(node) then
            print(string.format('A controller asked to play "%s", which the library of the app did not list as an item.', id))
            return
        end
        items[position] = Library.item(node)
    end
    local copy = Items.checkList(items, 'playFromLibrary', 1)
    Player.useBackend('mixer')
    Player.items = copy
    Player.mixer:setQueue(copy, command.index + 1, command.position or 0, true)
    Player.emit('queueChanged', {count = #copy})
end

-- Moves the queue to the player of its items, which stops what the other player played, and gives the mixer the settings of the queue.
function Player.useBackend(backend)
    if Player.backend == backend then
        return
    end
    if Player.backend == 'mixer' then
        Player.mixer:clear()
        handle:send('hideMixer')
    end
    if backend == 'mixer' then
        Player.mixer:setRate(Player.status.rate)
        Player.mixer:setRepeat(Player.status['repeat'])
        Player.mixer:setShuffle(Player.status.shuffle)
    end
    Player.backend = backend
end

-- Gives the player of the platform the settings of the queue that moved to it, after the queue, since a player without a queue may take none.
function Player.sendSettings()
    local status = Player.status
    handle:send('setRate', {rate = status.rate})
    handle:send('setRepeat', {['repeat'] = status['repeat']})
    handle:send('setShuffle', {shuffle = status.shuffle})
end

-- Pauses the queue while the system keeps the sound, so the controls offer a play, and plays it again once the interruption ends.
function Player.hearInterruption()
    if Player.status.state ~= 'playing' then
        return
    end
    Player.waiting = true
    if Player.backend == 'platform' then
        handle:send('pause')
    else
        Player.mixer:pause()
    end
end

function Player.hearResumption()
    if not Player.waiting then
        return
    end
    Player.waiting = false
    if Player.backend == 'platform' then
        handle:send('play')
    elseif Player.backend == 'mixer' then
        Player.mixer:play()
    end
end

-- A person who pauses or stops the queue during an interruption keeps it paused after its end.
function Player.stopWaiting()
    Player.waiting = false
    Player.updateSession()
end

-- Asks the system for the sound that an interruption took, since the person started the queue while it lasts. A queue that the system refuses pauses again and waits for the end of the interruption.
function Player.askForSound()
    haylen.spawn(function()
        local _, refusal = audio.endInterruptionAsync({owner = Player}):await()
        if refusal then
            Player.hearInterruption()
        end
    end, {owner = Player})
end

-- Takes what the native part plays as the app starts, such as a queue that a car started before the app ran or the queue of an app that restarted, since the player belongs to the process.
function Player.attach()
    haylen.spawn(function()
        local attached = handle:callAsync('attach', {}):await()
        if not attached then
            return
        end
        Player.library.served = attached.library
        if Player.library:active() then
            handle:send('setLibrary', {root = Player.library:convert(Player.library.source.root)})
        end
        if #attached.items > 0 and Player.backend == 'none' then
            Player.hearQueue({items = attached.items})
            Player.hearNativeStatus(attached.status)
        end
    end, {owner = Player})
end

Player.library = Library.new(handle, Items)
Player.mixer = MixerQueue.new(Player, Player.hearMixer)

if handle.native then
    handle:on('status', Player.hearNativeStatus, {owner = Player})
    handle:on('progress', function(progress)
        if Player.backend == 'platform' then
            Player.hearProgress(progress)
        end
    end, {owner = Player})
    handle:on('failed', Player.hearFailed, {owner = Player})
    handle:on('command', Player.hearCommand, {owner = Player})
    handle:on('queue', Player.hearQueue, {owner = Player})
    handle:on('libraryRequested', function(request) Player.library:answer(request) end, {owner = Player})
    events.on('audioInterrupted', Player.hearInterruption, {owner = Player})
    events.on('audioResumed', Player.hearResumption, {owner = Player})
    Player.attach()
end

-- Plays a new queue of items in place of the one that plays, from the item at `options.index` and the seconds of `options.position`, and plays it at once unless `options.play` is `false`. An empty list clears the queue. Returns a promise that resolves once the player took the queue.
function audioPlayer.setQueueAsync(items, options)
    options = Player.options(options, 'audioPlayer.setQueueAsync', {index = true, position = true, play = true})
    local list = Items.checkList(items, 'audioPlayer.setQueueAsync', 2)
    local index = options.index or 1
    local position = options.position or 0
    if #list > 0 then
        Player.checkIndex(index, #list, 'audioPlayer.setQueueAsync', 2)
    end
    Player.checkPosition(position, 'audioPlayer.setQueueAsync', 2)
    if options.play ~= nil and type(options.play) ~= 'boolean' then
        error('The option "play" of "audioPlayer.setQueueAsync" is a boolean.', 2)
    end

    local backend = #list > 0 and Items.backend(list, 'audioPlayer.setQueueAsync', 2) or Player.backend
    local play = options.play ~= false
    local moved = backend ~= Player.backend
    if not play or #list == 0 then
        Player.stopWaiting()
    end
    Player.useBackend(backend)
    Player.items = list
    Player.emit('queueChanged', {count = #list})

    if backend == 'platform' then
        local payload = {items = Items.nativeList(list), index = index - 1, position = position, play = play}
        local call = handle:callAsync('setQueue', payload, Player.callOptions(options))
        if moved then
            Player.sendSettings()
        end
        return call
    end
    return Player.command('setQueue', nil, options, function(mixer)
        if #list == 0 then
            return mixer:clear()
        end
        mixer:setQueue(list, index, position, play)
    end)
end

-- Adds items to the queue before the item at `options.index`, at its end by default. The items join the player of the queue, so they play through the same player as the items of the queue.
function audioPlayer.addAsync(items, options)
    options = Player.options(options, 'audioPlayer.addAsync', {index = true})
    local list = Items.checkList(items, 'audioPlayer.addAsync', 2)
    if #Player.items == 0 then
        return audioPlayer.setQueueAsync(items, {play = false, owner = options.owner, cancel = options.cancel})
    end
    local index = options.index or #Player.items + 1
    Player.checkIndex(index, #Player.items + 1, 'audioPlayer.addAsync', 2)
    local backend = #list > 0 and Items.backend(list, 'audioPlayer.addAsync', 2) or Player.backend
    if backend ~= Player.backend then
        error(string.format('The items of "audioPlayer.addAsync" play through %s, while the queue plays through %s. Set a queue of their own with "audioPlayer.setQueueAsync".', backend == 'mixer' and 'the mixer' or 'the player of the platform', Player.backend == 'mixer' and 'the mixer' or 'the player of the platform'), 2)
    end

    for offset, item in ipairs(list) do
        table.insert(Player.items, index + offset - 1, item)
    end
    Player.emit('queueChanged', {count = #Player.items})
    return Player.command('add', {items = Items.nativeList(list), index = index - 1}, options, function(mixer) mixer:add(list, index) end)
end

-- Removes the item at `index` from the queue. Removing the item that plays plays the item that takes its place.
function audioPlayer.removeAsync(index, options)
    options = Player.options(options, 'audioPlayer.removeAsync')
    Player.checkIndex(index, #Player.items, 'audioPlayer.removeAsync', 2)
    table.remove(Player.items, index)
    Player.emit('queueChanged', {count = #Player.items})
    return Player.command('remove', {index = index - 1}, options, function(mixer) mixer:remove(index) end)
end

-- Moves the item at `from` to `to`, where the indexes count in the queue before the move.
function audioPlayer.moveAsync(from, to, options)
    options = Player.options(options, 'audioPlayer.moveAsync')
    Player.checkIndex(from, #Player.items, 'audioPlayer.moveAsync', 2)
    Player.checkIndex(to, #Player.items, 'audioPlayer.moveAsync', 2)
    table.insert(Player.items, to, table.remove(Player.items, from))
    Player.emit('queueChanged', {count = #Player.items})
    return Player.command('move', {from = from - 1, to = to - 1}, options, function(mixer) mixer:move(from, to) end)
end

function audioPlayer.playAsync(options)
    options = Player.options(options, 'audioPlayer.playAsync')
    return Player.command('play', nil, options, function(mixer) mixer:play() end)
end

function audioPlayer.pauseAsync(options)
    options = Player.options(options, 'audioPlayer.pauseAsync')
    Player.stopWaiting()
    return Player.command('pause', nil, options, function(mixer) mixer:pause() end)
end

-- Stops the queue at the start of the current item, which a play starts again, and lets the controls of the system show that nothing plays.
function audioPlayer.stopAsync(options)
    options = Player.options(options, 'audioPlayer.stopAsync')
    Player.stopWaiting()
    return Player.command('stop', nil, options, function(mixer) mixer:stop() end)
end

function audioPlayer.seekAsync(position, options)
    options = Player.options(options, 'audioPlayer.seekAsync')
    Player.checkPosition(position, 'audioPlayer.seekAsync', 2)
    return Player.command('seek', {position = position}, options, function(mixer) mixer:seek(position) end)
end

-- Plays the item at `index` from the seconds of `options.position`, keeping whether the queue plays.
function audioPlayer.skipToAsync(index, options)
    options = Player.options(options, 'audioPlayer.skipToAsync', {position = true})
    Player.checkIndex(index, #Player.items, 'audioPlayer.skipToAsync', 2)
    local position = options.position or 0
    Player.checkPosition(position, 'audioPlayer.skipToAsync', 2)
    return Player.command('skipTo', {index = index - 1, position = position}, options, function(mixer) mixer:skipTo(index, position) end)
end

function audioPlayer.nextAsync(options)
    options = Player.options(options, 'audioPlayer.nextAsync')
    return Player.command('next', nil, options, function(mixer) mixer:next() end)
end

-- Goes to the item before the current one, or to the start of the current item once it played a few seconds, as the players of every platform do.
function audioPlayer.previousAsync(options)
    options = Player.options(options, 'audioPlayer.previousAsync')
    return Player.command('previous', nil, options, function(mixer) mixer:previous() end)
end

-- Sets the speed from 0.25 to 4. The player of the platform keeps the pitch, and the mixer raises the pitch with the speed.
function audioPlayer.setRateAsync(rate, options)
    options = Player.options(options, 'audioPlayer.setRateAsync')
    if type(rate) ~= 'number' or not (rate >= 0.25 and rate <= 4) then
        error(string.format('The function "audioPlayer.setRateAsync" takes a speed from 0.25 to 4, not %s.', tostring(rate)), 2)
    end
    return Player.set('setRate', 'rate', rate, options, function(mixer) mixer:setRate(rate) end)
end

function audioPlayer.setRepeatAsync(mode, options)
    options = Player.options(options, 'audioPlayer.setRepeatAsync')
    if not Player.kRepeats[mode] then
        error(string.format('The function "audioPlayer.setRepeatAsync" takes "off", "one" or "all", not "%s".', tostring(mode)), 2)
    end
    return Player.set('setRepeat', 'repeat', mode, options, function(mixer) mixer:setRepeat(mode) end)
end

function audioPlayer.setShuffleAsync(shuffle, options)
    options = Player.options(options, 'audioPlayer.setShuffleAsync')
    if type(shuffle) ~= 'boolean' then
        error(string.format('The function "audioPlayer.setShuffleAsync" takes a boolean, not a %s.', type(shuffle)), 2)
    end
    return Player.set('setShuffle', 'shuffle', shuffle, options, function(mixer) mixer:setShuffle(shuffle) end)
end

-- Sets how the mixer of the app yields while the player of the platform plays: `'duck'` lowers it, `'pause'` holds it and `'none'` keeps it as it is. It is `'duck'` until the app sets it.
function audioPlayer.setYield(mode)
    if not Player.kYields[mode] then
        error(string.format('The function "audioPlayer.setYield" takes "none", "duck" or "pause", not "%s".', tostring(mode)), 2)
    end
    Player.yield = mode
    Player.updateSession()
end

-- Sets the bus of the mixer that the items of the mixer play on, `'music'` until the app sets another, and moves the item that plays to it.
function audioPlayer.setBus(bus)
    if type(bus) ~= 'string' or bus == '' then
        error('The function "audioPlayer.setBus" takes the name of a bus of the mixer.', 2)
    end
    Player.mixer:setBus(bus)
end

-- Returns a new table of the state of the queue: `state`, `buffering`, `index`, `item`, `count`, `position`, `duration`, `buffered`, `rate`, `repeat`, `shuffle` and `player`, which is `'platform'`, `'mixer'` or `'none'`.
function audioPlayer.state()
    local status = Player.status
    local position = status.position
    if Player.backend == 'mixer' then
        position = Player.mixer:position()
    end
    return {
        state = status.state,
        buffering = status.buffering,
        index = status.index,
        item = status.index and Player.items[status.index],
        count = #Player.items,
        position = position,
        duration = status.duration,
        buffered = status.buffered,
        rate = status.rate,
        ['repeat'] = status['repeat'],
        shuffle = status.shuffle,
        player = Player.backend,
    }
end

-- Returns a new list of the items of the queue in the order of the queue.
function audioPlayer.queue()
    local copy = {}
    for position, item in ipairs(Player.items) do
        copy[position] = item
    end
    return copy
end

-- Adds the media library of the app, which replaces the library that a call added before and ends with its owner or the connection that it returns. The table `library` holds the `root` node and the function `children(id)`, which returns the nodes of a folder or a promise of them, and may hold `search(query)`, which returns the items that match.
function audioPlayer.addLibrary(library, options)
    options = Player.options(options, 'audioPlayer.addLibrary')
    if type(library) ~= 'table' or type(library.children) ~= 'function' then
        error('The function "audioPlayer.addLibrary" takes a table with a "root" node and a "children" function.', 2)
    end
    for key in pairs(library) do
        if key ~= 'root' and key ~= 'children' and key ~= 'search' then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    if library.search ~= nil and type(library.search) ~= 'function' then
        error('The "search" of the library of "audioPlayer.addLibrary" is a function.', 2)
    end
    Library.check(library.root, 'The "root" of the library', 2)
    return Player.library:add(library, options.owner)
end

-- Returns a promise of the nodes of a folder of the library, such as for the list templates of the Car Display plugin.
function audioPlayer.childrenAsync(id, options)
    options = Player.options(options, 'audioPlayer.childrenAsync')
    if type(id) ~= 'string' then
        error('The function "audioPlayer.childrenAsync" takes the id of a folder of the library.', 2)
    end
    return Call.start(options, function() return Player.library:list('children', id) end)
end

function audioPlayer.searchAsync(query, options)
    options = Player.options(options, 'audioPlayer.searchAsync')
    if type(query) ~= 'string' then
        error('The function "audioPlayer.searchAsync" takes the text of a search.', 2)
    end
    return Call.start(options, function() return Player.library:list('search', query) end)
end

-- Tells the cars and watches that list a folder of the library that its nodes changed, so they read it again.
function audioPlayer.refreshLibrary(id)
    if type(id) ~= 'string' then
        error('The function "audioPlayer.refreshLibrary" takes the id of a folder of the library.', 2)
    end
    Player.library:refresh(id)
end

-- Plays the items of the library of a folder from the item `id`, as a car does when the person picks an item, through the player of its items.
function audioPlayer.playFromLibraryAsync(parent, id, options)
    options = Player.options(options, 'audioPlayer.playFromLibraryAsync')
    if type(parent) ~= 'string' or type(id) ~= 'string' then
        error('The function "audioPlayer.playFromLibraryAsync" takes the ids of a folder of the library and of one of its items.', 2)
    end

    return Call.start(options, function()
        local items, index = {}, nil
        for _, node in ipairs(Player.library:list('children', parent)) do
            if Library.playable(node) then
                table.insert(items, Library.item(node))
                if node.id == id then
                    index = #items
                end
            end
        end
        if not index then
            error({code = 'failed', message = string.format('The folder "%s" of the library holds no item "%s".', parent, id)}, 0)
        end

        local done, message, failure = audioPlayer.setQueueAsync(items, {index = index, owner = options.owner, cancel = options.cancel}):await()
        if not done then
            error(failure or message, 0)
        end
        return true
    end)
end

-- Calls `listener(payload)` for each event of the player, as the README of the plugin lists them, and returns the connection of the listener. The table `options` takes `owner`.
function audioPlayer.on(event, listener, options)
    local channel = Player.signals[event]
    if not channel then
        error(string.format('The plugin "audio-player" has no event "%s". Its events are "stateChanged", "bufferingChanged", "itemChanged", "queueChanged", "progress", "failed" and "command".', tostring(event)), 2)
    end
    options = options or {}
    for key in pairs(options) do
        if key ~= 'owner' then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    return channel:connect(listener, {owner = options.owner})
end

return audioPlayer
