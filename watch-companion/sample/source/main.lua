-- The sample of the Watch Companion plugin, a run tracker. The watch app shows the pace as a gauge, a toggle of the music, a lap button with its flag and a link to the list of laps, the complications and the tile show the distance, and every action of the watch reaches the log of the phone, which the UI tests read. An action of the watch starts the app without a window when it does not run, and the app answers it. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons of the phone through the focus of the UI.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local watch = require('watch-companion')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kGoal = 5

function Sample.new()
    return setmetatable({lines = {}, laps = {}, distance = 3.2, music = true}, Sample)
end

-- Writes a line at the end of the log, which keeps its last lines.
function Sample:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > Sample.kMaxLines then
        table.remove(self.lines, 1)
    end
    if not self.gui then
        return
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Runs a call of the plugin and logs its result or its failure, which the UI tests read.
function Sample:run(name, call)
    haylen.spawn(function()
        local result, message, failure = call():await()
        if result == nil then
            self:log(string.format('The call "%s" failed with the code "%s": %s', name, tostring(failure and failure.code), message))
            return
        end
        self:log(string.format('The call "%s" succeeded.', name))
    end, {owner = self})
end

function Sample:screens()
    local laps = {}
    for index, lap in ipairs(self.laps) do
        laps[index] = {kind = 'text', id = 'lap' .. index, text = string.format('Lap %d at %.1f km', index, lap)}
    end
    if #laps == 0 then
        laps[1] = {kind = 'text', id = 'none', text = 'No laps yet', style = 'caption'}
    end
    return {
        {id = 'run', title = 'Run', items = {
            {kind = 'gauge', id = 'distance', title = 'Distance', value = self.distance, min = 0, max = Sample.kGoal, text = string.format('%.1f of %d km', self.distance, Sample.kGoal)},
            {kind = 'toggle', id = 'music', title = 'Music', on = self.music},
            {kind = 'button', id = 'lap', title = 'Lap', detail = string.format('%d so far', #self.laps), image = 'watch/flag.png'},
            {kind = 'link', id = 'laps', title = 'Laps', screen = 'laps'},
        }},
        {id = 'laps', title = 'Laps', items = laps},
    }
end

function Sample:summary()
    return {title = 'Run', text = string.format('%.1f km', self.distance), value = self.distance, min = 0, max = Sample.kGoal}
end

function Sample:sendScreens()
    self:run('setScreens', function() return watch.setScreensAsync(self:screens(), {owner = self}) end)
end

function Sample:sendSummary()
    self:run('setSummary', function() return watch.setSummaryAsync(self:summary(), {owner = self}) end)
end

-- Logs the state of the watch and, when the app starts, sends the screens and the summary to a watch that holds the watch app.
function Sample:checkState(starting)
    haylen.spawn(function()
        local state, message = watch.stateAsync({owner = self}):await()
        if not state then
            self:log('The state of the watch failed: ' .. message)
            return
        end
        self:log(string.format('State: supported=%s, paired=%s, installed=%s, reachable=%s.', tostring(state.supported), tostring(state.paired), tostring(state.installed), tostring(state.reachable)))
        if starting and state.installed then
            self:sendScreens()
            self:sendSummary()
        end
    end, {owner = self})
end

-- Answers an action of the watch: a lap adds a lap at the distance so far, and the music turns on or off.
function Sample:act(action)
    self:log(string.format('Action: %s %s on screen %s, queued=%s.', action.kind, action.item, action.screen, tostring(action.queued)))
    if action.item == 'lap' then
        table.insert(self.laps, self.distance)
        self.distance = math.min(self.distance + 0.4, Sample.kGoal)
        self:sendScreens()
        self:sendSummary()
        return string.format('Lap %d saved.', #self.laps)
    end
    if action.item == 'music' then
        self.music = action.on
        return action.on and 'Music on.' or 'Music off.'
    end
    return nil
end

-- A wrong screen raises its sentence at the call, which the log shows.
function Sample:checkWrongScreen()
    local checked, message = pcall(watch.setScreensAsync, {{id = 'run', items = {{kind = 'link', id = 'laps', title = 'Laps', screen = 'missing'}}}})
    self:log(checked and 'The wrong screen passed.' or message)
end

function Sample:enter()
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Watch Companion on "' .. haylen.platform .. '", started for "' .. haylen.launchReason() .. '"', font = 'title'},
        ui.label{text = 'Open the watch app, press Lap or turn the music on and off. Each action shows here, and the complications and the tile show the distance.', color = 'textMuted', wrap = true},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'screens', text = 'Send screens', onClick = function() self:sendScreens() end},
            ui.button{id = 'summary', text = 'Send summary', onClick = function() self:sendSummary() end},
            ui.button{id = 'state', text = 'Check state', onClick = function() self:checkState(false) end},
            ui.button{id = 'wrong', text = 'Check a wrong screen', onClick = function() self:checkWrongScreen() end},
        },
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('screens', 'focus')

    watch.onAction(function(action)
        return self:act(action)
    end, {owner = self})
    watch.onStateChanged(function(state)
        self:log(string.format('State changed: installed=%s, reachable=%s.', tostring(state.installed), tostring(state.reachable)))
    end, {owner = self})
    watch.onAnswerFailed(function(failure)
        self:log(string.format('The answer to "%s" failed: %s', failure.id, failure.message))
    end, {owner = self})

    self:log(string.format('The watch app runs here: %s.', tostring(watch.available())))
    self:checkState(true)
end

function Sample:exit()
    self.gui:unmount()
end

scene.push(Sample.new())
