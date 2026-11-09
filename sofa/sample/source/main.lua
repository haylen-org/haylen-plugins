-- The sample of the SOFA plugin: it loads the head of `content/heads/sphere.sofa`, shows what the set holds and plays a tone that circles the head, binaural through the set of the file or through the head that the engine generates. The buttons take the mouse, touch, the keyboard, gamepads and TV remotes.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local scene = require('haylen.scene')
local sofa = require('sofa')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

-- The tone turns once around the head every 4 seconds, 2 meters away and level with the ears.
local kTurnSeconds = 4
local kDistance = 2
local kToneRate = 22050

function Sample.new()
    return setmetatable({angle = 0}, Sample)
end

-- Makes a second of a soft 440 Hz tone that loops without a click, since the second holds a whole number of its periods.
function Sample.makeTone()
    local samples = {}
    for index = 1, kToneRate do
        local value = math.sin(index * 2 * math.pi * 440 / kToneRate) * 6000
        samples[index] = string.pack('<h', math.floor(value))
    end

    return audio.newSound(table.concat(samples), {format = 'int16', sampleRate = kToneRate, channels = 1})
end

-- Plays the tone again, since a binaural voice keeps the responses it started with.
function Sample:restart(head)
    if self.voice then
        self.voice:stop()
    end

    self.voice = audio.play(self.tone, {loop = true, position = self:place(), panningModel = 'hrtf'})
    self.gui:replaceChildren('head', {ui.label{text = 'Playing with ' .. head .. '.', color = 'textMuted'}})
end

function Sample:place()
    return {x = math.sin(self.angle) * kDistance, y = 0, z = -math.cos(self.angle) * kDistance}
end

function Sample:enter()
    self.head = assets.load('heads/sphere.sofa')
    self.tone = Sample.makeTone()

    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        gap = 24,
        padding = 32,
        ui.label{text = 'SOFA heads', font = 'title'},
        ui.label{text = 'Put on headphones. The tone circles your head through the responses of the ears of the head that plays it.', color = 'textMuted', wrap = true},
        ui.card{ui.column{gap = 8,
            ui.label{text = 'Asset type ' .. self.head.type},
            ui.label{text = 'Sample rate ' .. self.head.value.sampleRate .. ' Hz'},
            ui.label{text = 'Length ' .. self.head.value.length .. ' samples'},
            ui.label{text = 'Directions ' .. self.head.value.directionCount},
        }},
        ui.row{gap = 16,
            ui.button{id = 'sofa', text = 'Head of the SOFA file', variant = 'primary', onClick = function() self:useFile() end},
            ui.button{id = 'engine', text = 'Head of the engine', onClick = function() self:useEngine() end},
        },
        ui.column{id = 'head'},
    }})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('sofa', 'focus')
    self:useFile()
end

function Sample:useFile()
    sofa.use(self.head)
    self:restart('the head of the SOFA file')
end

function Sample:useEngine()
    audio.setHrtfSet(nil)
    self:restart('the head of the engine')
end

function Sample:update(dt)
    self.angle = (self.angle + dt * 2 * math.pi / kTurnSeconds) % (2 * math.pi)
    self.voice.position = self:place()
end

function Sample:exit()
    self.voice:stop()
    audio.setHrtfSet(nil)
    self.gui:unmount()
end

scene.push(Sample.new())
