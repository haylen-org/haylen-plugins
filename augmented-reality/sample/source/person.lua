-- A person whom the camera sees in a running session: a hat on the head, a block on each joint of the body, longer along the way that the joint faces, and the strongest expressions of the face.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local SessionView = require('session-view')

local Person = haylen.class('Person', SessionView)

Person.optional = {'lightEstimation'}

-- The hat in meters, and how far its middle stands above the middle of the head.
Person.hatHeight = 0.24
Person.hatLift = 0.23

-- How many expressions the lines name, and the weight from which one counts.
Person.shown = 4
Person.least = 0.2

Person.hatMesh = graphics3d.primitives.cylinder({topRadius = 0, bottomRadius = 0.09, height = Person.hatHeight, radialSegments = 48})
Person.jointMesh = graphics3d.primitives.roundedBox({size = m.vec3(0.04, 0.04, 0.1), radius = 0.012, segments = 4})

function Person:init(session, owner)
    Person.super.init(self, session, owner)
    self.jointMeshes = graphics3d.newMesh(Person.jointMesh)
    self.left = graphics3d.newMaterial({baseColor = m.color('#FFE4572E'), roughness = 0.6})
    self.right = graphics3d.newMaterial({baseColor = m.color('#FF669BBC'), roughness = 0.6})
    self.middle = graphics3d.newMaterial({baseColor = m.color('#FFF3A712'), roughness = 0.6})
    self.joints = {}
    self.hat = self.world:add({mesh = graphics3d.newMesh(Person.hatMesh), materials = {self.middle}, visible = false})
    self.gui:command('leave', 'focus')
end

-- Moves the hat and the blocks to the person, and returns what the session knows of them now.
function Person:follow()
    local body, face = self.session.body, self.session.face
    if face.tracked then
        self:wear(face.location)
        return self:readFace(face)
    end

    self:wear(body.joints.head)
    local count = 0
    for name, joint in pairs(body.joints) do
        local block = self.joints[name] or self:addJoint(name)
        block.visible = joint.tracked
        if joint.tracked then
            block.transform = m.compose(joint.position, joint.orientation)
            count = count + 1
        end
    end
    return {body.tracked and string.format('The body has %d joints.', count) or 'Point the camera at a person.'}
end

function Person:wear(head)
    self.hat.visible = head.tracked
    if head.tracked then
        self.hat.transform = m.compose(head.position + head.orientation:rotate(m.up()) * Person.hatLift, head.orientation)
    end
end

function Person:addJoint(name)
    local material = self.middle
    if string.find(name, '^left') then
        material = self.left
    elseif string.find(name, '^right') then
        material = self.right
    end
    local block = self.world:add({mesh = self.jointMeshes, materials = {material}, visible = false})
    self.joints[name] = block
    return block
end

function Person:readFace(face)
    local strongest = {}
    for _, name in ipairs(animation3d.faceExpressions) do
        if face.expressions[name] >= Person.least then
            strongest[#strongest + 1] = name
        end
    end
    table.sort(strongest, function(first, second) return face.expressions[first] > face.expressions[second] end)

    local lines = {#strongest > 0 and 'The face makes these expressions.' or 'The face rests.'}
    for index = 1, math.min(#strongest, Person.shown) do
        local name = strongest[index]
        lines[#lines + 1] = string.format('%s: %.2f.', name, face.expressions[name])
    end
    return lines
end

return Person
