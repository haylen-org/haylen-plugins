-- The room of the person in a running session: a ring where a ray from the middle of the view meets a surface, a block on an anchor for each press of the button, lit by the light that the runtime estimates, and a line for each part of the room that the session knows.
local ar = require('augmented-reality')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local SessionView = require('session-view')

local Room = haylen.class('Room', SessionView)

-- What the session needs and what it uses where the device has it.
Room.required = {'hitTest'}
Room.optional = {'planeDetection', 'meshDetection', 'anchors', 'lightEstimation', 'depthSensing', 'cameraAccess'}

-- The side of a block in meters and the colors that the blocks take in turn.
Room.side = 0.12
Room.colors = {'#FFE4572E', '#FFF3A712', '#FF29335C', '#FF669BBC', '#FFA8C686'}

Room.blockMesh = graphics3d.primitives.roundedBox({size = m.vec3(Room.side, Room.side, Room.side), radius = 0.012, segments = 5})
Room.ringMesh = graphics3d.primitives.ring({innerRadius = 0.07, outerRadius = 0.085, thetaSegments = 64})

function Room:init(session, owner)
    Room.super.init(self, session, owner)
    self.blocks = {}
    self.blockMeshes = graphics3d.newMesh(Room.blockMesh)

    local white = m.color('#FFFFFFFF')
    local glow = graphics3d.newMaterial({baseColor = white, emissiveColor = white, emissiveStrength = 1 / ar.exposure})
    self.ring = self.world:add({mesh = graphics3d.newMesh(Room.ringMesh), materials = {glow}, castsShadows = false, visible = false})
    self.gui:command('place', 'focus')
end

function Room:buttons()
    return {
        ui.button{id = 'clear', text = 'Clear', onClick = function() self:clear() end},
        ui.button{id = 'place', text = 'Place a block', variant = 'primary', onClick = function() self:place() end},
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

-- Moves the ring and the blocks, and returns what the session knows of the room now, one line for each part.
function Room:follow()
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

    local session = self.session
    local light = session.light
    local depth = session:depthAt(0.5, 0.5)
    return {
        hit and string.format('The ring lies on a %s, %.2f m away.', hit.kind, hit.distance) or 'Move slowly until the ring lies on a surface.',
        string.format('Planes: %d. Meshes: %d. Blocks: %d.', #session.planes, #session.sceneMeshes, #self.blocks),
        light and string.format('Light: %d lux.', math.floor(light.ambientIntensity + 0.5)) or 'Light: no estimate.',
        depth and depth > 0 and string.format('Depth at the middle: %.2f m.', depth) or 'Depth at the middle: none.',
    }
end

return Room
