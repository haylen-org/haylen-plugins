-- The sample of the Haptic Feedback plugin: a button for every call of the plugin, and the answer of each one, which says why where the device cannot play it. The buttons take the mouse, touch, the keyboard, gamepads and TV remotes.
local haylen = require('haylen')
local hapticFeedback = require('haptic-feedback')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

local kMaxLines = 40

-- Each button plays one feedback with the Lua that calls it, and the last one passes a vibration that raises.
Sample.actions = {
    {id = 'short', text = 'Vibrate for 80 ms', code = 'hapticFeedback.vibrateAsync(0.08)', play = function() return hapticFeedback.vibrateAsync(0.08) end},
    {id = 'long', text = 'Vibrate for 1 second', code = 'hapticFeedback.vibrateAsync(1)', play = function() return hapticFeedback.vibrateAsync(1) end},
    {id = 'light', text = 'Light impact', code = "hapticFeedback.impactAsync('light')", play = function() return hapticFeedback.impactAsync('light') end},
    {id = 'medium', text = 'Medium impact', code = "hapticFeedback.impactAsync('medium')", play = function() return hapticFeedback.impactAsync('medium') end},
    {id = 'heavy', text = 'Heavy impact', code = "hapticFeedback.impactAsync('heavy')", play = function() return hapticFeedback.impactAsync('heavy') end},
    {id = 'selection', text = 'Selection tick', code = 'hapticFeedback.selectionAsync()', play = function() return hapticFeedback.selectionAsync() end},
    {id = 'success', text = 'Success', code = "hapticFeedback.notificationAsync('success')", play = function() return hapticFeedback.notificationAsync('success') end},
    {id = 'warning', text = 'Warning', code = "hapticFeedback.notificationAsync('warning')", play = function() return hapticFeedback.notificationAsync('warning') end},
    {id = 'error', text = 'Error', code = "hapticFeedback.notificationAsync('error')", play = function() return hapticFeedback.notificationAsync('error') end},
    {id = 'invalid', text = 'Vibrate for 0 seconds', code = 'hapticFeedback.vibrateAsync(0)', play = function() return hapticFeedback.vibrateAsync(0) end},
}

function Sample.new()
    return setmetatable({lines = {}}, Sample)
end

function Sample:log(text)
    print(text)
    table.insert(self.lines, 1, text)
    self.lines[kMaxLines + 1] = nil
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 8, children = labels}})
end

-- Plays the feedback in a task of the scene, which waits for the answer and ends with the scene. Invalid arguments raise at once.
function Sample:play(action)
    local started, promise = pcall(action.play)
    if not started then
        self:log(string.format('The call "%s" raised: %s', action.code, promise))
        return
    end

    haylen.spawn(function()
        local _, message, failure = promise:await()
        if failure then
            self:log(string.format('The call "%s" failed with "%s": %s', action.code, tostring(failure.code), message))
            return
        end
        self:log(string.format('The call "%s" played.', action.code))
    end, {owner = self})
end

function Sample:enter()
    local buttons = {}
    for index, action in ipairs(Sample.actions) do
        buttons[index] = ui.button{id = action.id, text = action.text, variant = index == 1 and 'primary' or nil, onClick = function() self:play(action) end}
    end

    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        gap = 24,
        padding = 32,
        ui.label{text = 'Haptics on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{text = 'Each button plays a vibration or a feedback of the haptic engine, and the answer arrives below.', color = 'textMuted', wrap = true},
        ui.row{grow = 1, gap = 24, align = 'stretch',
            ui.scroll{width = 520, grow = 0, align = 'stretch', ui.column{gap = 12, alignItems = 'stretch', children = buttons}},
            ui.card{grow = 1, align = 'stretch', ui.scroll{grow = 1, height = 0, ui.column{id = 'lines'}}},
        },
    }})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('short', 'focus')
    self:log('Press a button to play its feedback.')
end

scene.push(Sample.new())
