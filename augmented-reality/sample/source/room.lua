-- The room of the person in a running session: a ring where a ray from the middle of the view meets a surface, a block on an anchor for each press of the button, lit by the light that the runtime estimates, and a line for each part of the room that the session knows.
local ar = require('augmented-reality')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local Room = haylen.class('Room')

-- The features that the session uses where the device has them.
Room.features = {'planeDetection', 'meshDetection', 'anchors', 'lightEstimation', 'depthSensing', 'cameraAccess'}

-- The side of a block in meters and the colors that the blocks take in turn.
Room.side = 0.12
Room.colors = {'#FFE4572E', '#FFF3A712', '#FF29335C', '#FF669BBC', '#FFA8C686'}

Room.blockMesh = graphics3d.primitives.roundedBox({size = m.vec3(Room.side, Room.side, Room.side), radius = 0.012, segments = 5})
Room.ringMesh = graphics3d.primitives.ring({innerRadius = 0.07, outerRadius = 0.085, thetaSegments = 64})

-- The light where the runtime estimates none: a sky and a key from above the person, in lux.
Room.sky = 220
Room.key = 280

function Room:init(session, owner)
    self.session = session
    self.blocks = {}
    self.gui = ui.mount(self:frame(), {owner = owner, placement = 'screen'})
    self.world = graphics3d.renderWorld(nodes.newWorld({owner = self.gui}))
    self.skyLight = self.world:addLight({type = 'hemisphere', color = m.color('#FFF4F1EC'), groundColor = m.color('#FFD8CDBE'), intensity = Room.sky})
    self.keyLight = self.world:addLight({type = 'directional', color = m.color('#FFFFF6EA'), intensity = Room.key, direction = m.vec3(0.3, -0.85, -0.4)})
    self.camera = graphics3d.newCamera({exposure = ar.exposure, nearPlane = 0.05, farPlane = 50, post = {toneMapping = 'none'}})
    self.blockMeshes = graphics3d.newMesh(Room.blockMesh)

    local white = m.color('#FFFFFFFF')
    local glow = graphics3d.newMaterial({baseColor = white, emissiveColor = white, emissiveStrength = 1 / ar.exposure})
    self.ring = self.world:add({mesh = graphics3d.newMesh(Room.ringMesh), materials = {glow}, castsShadows = false, visible = false})
    self.gui:command('place', 'focus')
end

function Room:frame()
    return ui.stack{id = 'room', align = 'stretch', onCancel = function() self:leave() end,
        ui.card{anchor = 'stretchTop', margin = {12, 12, 0, 12}, padding = {12, 16},
            ui.label{id = 'facts', text = 'Move slowly around the room.', font = 'caption', wrap = true},
        },
        ui.row{anchor = 'stretchBottom', margin = {0, 12, 24, 12}, gap = 12, justify = 'center',
            ui.button{id = 'leave', text = 'Done', onClick = function() self:leave() end},
            ui.button{id = 'clear', text = 'Clear', onClick = function() self:clear() end},
            ui.button{id = 'place', text = 'Place a block', variant = 'primary', onClick = function() self:place() end},
        },
    }
end

-- Fixes a block to the world where the ring lies.
function Room:place()
    local hit = self.aim and self.aim.hits[1]
    if not hit then
        return
    end

    local color = m.color(Room.colors[#self.blocks % #Room.colors + 1])
    local material = graphics3d.newMaterial({baseColor = color, roughness = 0.6})
    local block = self.world:add({mesh = self.blockMeshes, materials = {material}, visible = false})
    local anchor = self.session:addAnchor({position = hit.position, orientation = hit.orientation, owner = self.gui})
    self.blocks[#self.blocks + 1] = {anchor = anchor, instance = block}
end

function Room:clear()
    for _, block in ipairs(self.blocks) do
        block.anchor:remove()
        self.world:remove(block.instance)
    end
    self.blocks = {}
end

function Room:leave()
    local state = self.session.state
    if state ~= 'stopping' and state ~= 'ended' then
        self.session:close()
    end
end

function Room:isOver()
    return self.session.state == 'ended'
end

function Room:close()
    self.gui:close()
end

function Room:update()
    if not self.session.running then
        return
    end

    self.aim = self.aim or self.session:addHitTest({owner = self.gui})
    local hit = self.aim.hits[1]
    self.ring.visible = hit ~= nil
    if hit then
        self.ring.transform = m.compose(hit.position + hit.orientation:rotate(m.up()) * 0.004, hit.orientation)
    end

    for _, block in ipairs(self.blocks) do
        local anchor = block.anchor
        block.instance.visible = anchor.tracked
        block.instance.transform = m.compose(anchor.position + anchor.orientation:rotate(m.up()) * (Room.side / 2), anchor.orientation)
    end

    self:followLight()
    self.gui:set('facts', {text = self:facts(hit)})
end

-- The ambient light of the room reaches the surfaces by itself, so only the strongest light follows the estimate here.
function Room:followLight()
    local light = self.session.light
    self.skyLight.visible = light == nil
    if light and light.mainIntensity > 0 then
        self.keyLight.direction = light.mainDirection
        self.keyLight.color = light.mainColor
        self.keyLight.intensity = light.mainIntensity
    end
end

-- What the session knows of the room now, one line for each part.
function Room:facts(hit)
    local session = self.session
    local light = session.light
    local depth = session:depthAt(0.5, 0.5)
    local lines = {
        'The runtime "' .. session.runtime .. '" gives ' .. table.concat(session.features, ', ') .. '.',
        hit and string.format('The ring lies on a %s, %.2f m away.', hit.kind, hit.distance) or 'Move slowly until the ring lies on a surface.',
        string.format('Planes: %d. Meshes: %d. Blocks: %d.', #session.planes, #session.sceneMeshes, #self.blocks),
        light and string.format('Light: %d lux.', math.floor(light.ambientIntensity + 0.5)) or 'Light: no estimate.',
        depth and depth > 0 and string.format('Depth at the middle: %.2f m.', depth) or 'Depth at the middle: none.',
    }
    return table.concat(lines, '\n')
end

function Room:render()
    graphics3d.renderSession(self.world, self.session, self.camera)
end

return Room
