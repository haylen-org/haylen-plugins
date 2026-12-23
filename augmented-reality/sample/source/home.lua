-- The page of the app before a session: whether the device runs augmented reality, the state of the camera and the button that opens the room, which shows in this scene until its session ends.
local ar = require('augmented-reality')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local Room = require('room')

local Home = haylen.class('Home')

-- What the page says for each answer of `xr.sessionSupportAsync`, before the reason of the runtime.
Home.answers = {
    granted = 'This device runs augmented reality.',
    prompt = 'This device runs augmented reality once you allow it.',
    denied = 'You keep augmented reality from the app.',
    unsupported = 'This device runs no augmented reality.',
}

function Home:enter()
    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        gap = 24,
        padding = 32,
        ui.label{text = 'Augmented reality on "' .. haylen.platform .. '"', font = 'title', wrap = true},
        ui.label{id = 'support', text = 'The app asks the device.', wrap = true},
        ui.label{id = 'camera', text = '', color = 'textMuted', wrap = true},
        ui.button{id = 'open', text = 'Open the room', variant = 'primary', enabled = false, onClick = function() self:open() end},
        ui.label{id = 'failure', text = '', color = 'textMuted', wrap = true},
    }})
    self:check()
end

-- Shows whether a session would open and the state of the permission of the camera.
function Home:check()
    scene.spawn(self, function()
        local support = xr.sessionSupportAsync('immersiveAr', {owner = self}):await()
        local opens = support.state == 'granted' or support.state == 'prompt'
        self:say('support', Home.answers[support.state] .. (support.message ~= '' and ' ' .. support.message or ''))
        self.gui:set('open', {enabled = opens})
        if opens then
            self.gui:command('open', 'focus')
        end

        local state, message = ar.permission():await()
        self:say('camera', state and 'The permission of the camera is "' .. state .. '".' or message)
    end)
end

function Home:open()
    self.gui:set('open', {enabled = false})
    self:say('failure', '')
    scene.spawn(self, function()
        local session, message = xr.requestSessionAsync({mode = 'immersiveAr', space = 'localFloor', required = {'hitTest'}, optional = Room.features, owner = self}):await()
        if not session then
            self:say('failure', message)
            self:check()
            return
        end

        self.gui.visible = false
        self.room = Room(session, self)
    end)
end

function Home:update()
    if not self.room then
        return
    end

    if self.room:isOver() then
        self.room:close()
        self.room = nil
        self.gui.visible = true
        self:check()
        return
    end

    self.room:update()
end

function Home:render()
    if self.room then
        self.room:render()
    end
end

function Home:say(label, text)
    self.gui:set(label, {text = text})
end

return Home
