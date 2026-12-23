-- The page of the app before a session: whether the device runs augmented reality, the state of the camera and the buttons that open the room, the body or the face of a person, whose session shows in this scene until it ends.
local ar = require('augmented-reality')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local Person = require('person')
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
        ui.button{id = 'room', text = 'Open the room', variant = 'primary', enabled = false, onClick = function() self:open(Room, Room.required) end},
        ui.button{id = 'body', text = 'Follow a body', enabled = false, onClick = function() self:open(Person, {'bodyTracking'}) end},
        ui.button{id = 'face', text = 'Follow your face', enabled = false, onClick = function() self:open(Person, {'faceTracking'}) end},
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
        self:enable(opens)
        if opens then
            self.gui:command('room', 'focus')
        end

        local state, message = ar.permission():await()
        self:say('camera', state and 'The permission of the camera is "' .. state .. '".' or message)
    end)
end

function Home:enable(opens)
    for _, button in ipairs({'room', 'body', 'face'}) do
        self.gui:set(button, {enabled = opens})
    end
end

-- Opens a session with the features that the class `viewClass` uses and shows it, or says why the device refuses it.
function Home:open(viewClass, required)
    self:enable(false)
    self:say('failure', '')
    scene.spawn(self, function()
        local session, message = xr.requestSessionAsync({mode = 'immersiveAr', space = 'localFloor', required = required, optional = viewClass.optional, owner = self}):await()
        if not session then
            self:say('failure', message)
            self:check()
            return
        end

        self.gui.visible = false
        self.view = viewClass(session, self)
    end)
end

function Home:update()
    if not self.view then
        return
    end

    if self.view:isOver() then
        self.view:close()
        self.view = nil
        self.gui.visible = true
        self:check()
        return
    end

    self.view:update()
end

function Home:render()
    if self.view then
        self.view:render()
    end
end

function Home:say(label, text)
    self.gui:set(label, {text = text})
end

return Home
