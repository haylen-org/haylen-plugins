-- The sample of the App Tracking Transparency plugin: the state of the permission `tracking` with what it means, a button for every call of the plugin and the answer of each one. The buttons take the mouse, touch, the keyboard, gamepads and TV remotes.
local haylen = require('haylen')
local json = require('json')
local tracking = require('app-tracking-transparency')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

Sample.maxLines = 40

-- What each state of the permission means for the app.
Sample.meanings = {
    prompt = 'The person has not answered yet. Asking shows the prompt of the system, once in the life of the app.',
    granted = 'The app may read the advertising identifier.',
    denied = 'The person does not allow tracking, and only the settings of the system change that.',
    unknown = 'The system does not tell the state.',
}

-- Each button runs one call with the Lua that it shows, and a call of the permission answers the state that the card shows.
Sample.actions = {
    {id = 'state', text = 'Read the permission', code = 'tracking.permissionAsync()', run = tracking.permissionAsync, state = true},
    {id = 'request', text = 'Ask for tracking', code = 'tracking.requestPermissionAsync()', run = tracking.requestPermissionAsync, state = true},
    {id = 'identifier', text = 'Read the advertising identifier', code = 'tracking.advertisingIdAsync()', run = tracking.advertisingIdAsync},
}

function Sample.new()
    return setmetatable({lines = {}}, Sample)
end

function Sample:log(text)
    print(text)
    table.insert(self.lines, 1, text)
    self.lines[Sample.maxLines + 1] = nil

    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 8, children = labels}})
end

function Sample:showState(state)
    self.gui:set('permission', {text = 'Tracking is "' .. state .. '".'})
    self.gui:set('meaning', {text = Sample.meanings[state]})
end

-- Runs the call in a task of the scene, which waits for the answer, such as the one of the prompt, and ends with the scene.
function Sample:run(action)
    haylen.spawn(function()
        local result, message, failure = action.run():await()
        if failure then
            self:log(string.format('The call "%s" failed with "%s": %s', action.code, tostring(failure.code), message))
            return
        end

        self:log(string.format('The call "%s" answered %s.', action.code, json.encode(result)))
        if action.state then
            self:showState(result)
        end
    end, {owner = self})
end

function Sample:enter()
    local buttons = {}
    for index, action in ipairs(Sample.actions) do
        buttons[index] = ui.button{id = action.id, text = action.text, variant = index == 1 and 'primary' or nil, onClick = function() self:run(action) end}
    end

    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        gap = 24,
        padding = 32,
        ui.label{text = 'Tracking on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{text = 'Each button runs one call of the plugin. The state shows on the card, and every answer arrives below it.', color = 'textMuted', wrap = true},
        ui.row{grow = 1, gap = 24, align = 'stretch',
            ui.scroll{width = 560, grow = 0, align = 'stretch', ui.column{gap = 12, alignItems = 'stretch', children = buttons}},
            ui.column{grow = 1, gap = 24, align = 'stretch',
                ui.card{ui.column{gap = 12,
                    ui.label{id = 'permission', text = 'No state yet.', font = 'heading', wrap = true},
                    ui.label{id = 'meaning', text = tracking.supported() and 'Read the permission or ask for it.' or 'The plugin has no native part here, so every call fails with "noHandler".', color = 'textMuted', wrap = true},
                }},
                ui.card{grow = 1, ui.scroll{grow = 1, height = 0, ui.column{id = 'lines'}}},
            },
        },
    }})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('state', 'focus')
    self:log('Press a button to run its call. The system shows its prompt only while the state is "prompt".')
end

scene.push(Sample.new())
