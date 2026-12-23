-- A running session on the screen: the world that the app draws over the camera, its light, the lines of facts and the bar of buttons, which `Room` and `Person` fill.
local ar = require('augmented-reality')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local SessionView = haylen.class('SessionView')

-- The light where the runtime estimates none: a sky and a key from above the person, in lux.
SessionView.sky = 220
SessionView.key = 280

function SessionView:init(session, owner)
    self.session = session
    self.gui = ui.mount(self:frame(), {owner = owner, placement = 'screen'})
    self.world = graphics3d.renderWorld(nodes.newWorld({owner = self.gui}))
    self.skyLight = self.world:addLight({type = 'hemisphere', color = m.color('#FFF4F1EC'), groundColor = m.color('#FFD8CDBE'), intensity = SessionView.sky})
    self.keyLight = self.world:addLight({type = 'directional', color = m.color('#FFFFF6EA'), intensity = SessionView.key, direction = m.vec3(0.3, -0.85, -0.4)})
    self.camera = graphics3d.newCamera({exposure = ar.exposure, nearPlane = 0.05, farPlane = 50, post = {toneMapping = 'none'}})
end

function SessionView:frame()
    return ui.stack{id = 'session', align = 'stretch', onCancel = function() self:leave() end,
        ui.card{anchor = 'stretchTop', margin = {12, 12, 0, 12}, padding = {12, 16},
            ui.label{id = 'facts', text = 'The session starts.', font = 'caption', wrap = true},
        },
        ui.row{anchor = 'stretchBottom', margin = {0, 12, 24, 12}, gap = 12, justify = 'center',
            ui.button{id = 'leave', text = 'Done', onClick = function() self:leave() end},
            table.unpack(self:buttons()),
        },
    }
end

-- The buttons of the bar after the one that ends the session.
function SessionView:buttons()
    return {}
end

function SessionView:leave()
    local state = self.session.state
    if state ~= 'stopping' and state ~= 'ended' then
        self.session:close()
    end
end

function SessionView:isOver()
    return self.session.state == 'ended'
end

function SessionView:close()
    self.gui:close()
end

function SessionView:update()
    if not self.session.running then
        return
    end

    local lines = self:follow()
    self:followLight()
    table.insert(lines, 1, 'The runtime "' .. self.session.runtime .. '" gives ' .. table.concat(self.session.features, ', ') .. '.')
    self.gui:set('facts', {text = table.concat(lines, '\n')})
end

-- The ambient light of the room reaches the surfaces by itself, so only the strongest light follows the estimate here.
function SessionView:followLight()
    local light = self.session.light
    self.skyLight.visible = light == nil
    if light and light.mainIntensity > 0 then
        self.keyLight.direction = light.mainDirection
        self.keyLight.color = light.mainColor
        self.keyLight.intensity = light.mainIntensity
    end
end

function SessionView:render()
    graphics3d.renderSession(self.world, self.session, self.camera)
end

return SessionView
