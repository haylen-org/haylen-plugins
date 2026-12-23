-- The first scene of the sample, which asks for the name of the player and the address of the server and opens the meadow there.
local events = require('haylen.events')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local Meadow = require('meadow')

local Menu = {}
Menu.__index = Menu

function Menu.new(address)
    return setmetatable({address = address, name = 'Player', opening = false}, Menu)
end

function Menu:enter()
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 48,
        ui.label{text = 'Fireflies in the meadow', font = 'title'},
        ui.label{text = 'Gather more fireflies than the others before the time runs out. Dash into a runner to scatter some of the ones it holds.', wrap = true},
        ui.row{gap = 16, wrap = true,
            ui.textField{id = 'name', value = self.name, placeholder = 'Your name', width = 320, onChange = function(event) self.name = event.value end},
            ui.textField{id = 'address', value = self.address, placeholder = 'Address of the server', keyboard = 'url', autocapitalize = 'none', width = 420, onChange = function(event) self.address = event.value end},
            ui.button{id = 'play', text = 'Play', onClick = function() self:play() end},
        },
        ui.label{id = 'notice', text = '', wrap = true},
    }}, {owner = self})
    self.gui:command('play', 'focus')

    events.on('sceneLoadFailed', function(failure)
        self:showNotice(failure.error)
        return true
    end, {owner = self})
end

function Menu:showNotice(text)
    print(text)
    self.opening = false
    self.gui:set('notice', {text = text})
end

function Menu:play()
    if self.opening then
        return
    end
    self:showNotice(string.format('Opening the meadow at "%s".', self.address))
    self.opening = true
    scene.push(Meadow.new(self.address, self.name, function(ending) self:showNotice(ending) end))
end

return Menu
