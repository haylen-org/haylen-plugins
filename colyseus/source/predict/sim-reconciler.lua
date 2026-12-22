-- The rollback of a whole simulation that the app steps, such as a physics world: `world` holds what the step moves, and every instance of the state in it is replaced by a copy of its fields that the step moves and that takes the state of the server on a correction, while the function `adopt` restores the rest. The numbers that it renders, the pose, are the numbers of those copies, named `<part>.<field>`, with the numbers that the function `pose` returns.
local SchemaType = require('colyseus.schema.schema-type')
local RollbackController = require('colyseus.predict.rollback-controller')
local SchemaFields = require('colyseus.predict.schema-fields')

local SimReconciler = setmetatable({}, {__index = RollbackController})

function SimReconciler.__index(self, key)
    local value = RollbackController.property(self, key)
    if value ~= nil then
        return value
    end
    return SimReconciler[key]
end

-- Makes the simulation from the options of `predict:addSim`, whose `world` it binds in place, raising at the caller `level` levels up.
function SimReconciler.new(options, tracker, diagnostics, clock, level)
    local world = options.world
    local simulation = setmetatable({
        world = world,
        bindings = {},
        currentPose = {},
        poseFields = {},
        customFields = {},
        fieldsReady = false,
        poseFrom = {},
        poseTo = {},
        renderPose = {},
        poseDirty = true,
        step = options.step,
        adopt = options.adopt,
        readPose = options.pose,
        interpolate = options.interpolate,
    }, SimReconciler)
    RollbackController.init(simulation, options, diagnostics, clock, level + 1)

    local parts = {}
    for part in pairs(world) do
        parts[#parts + 1] = part
    end
    table.sort(parts, function(a, b)
        return tostring(a) < tostring(b)
    end)
    for _, part in ipairs(parts) do
        simulation:bindPart(part, tracker, level + 1)
    end
    if #simulation.bindings == 0 and simulation.adopt == nil then
        error('A simulation needs a point to restore: put instances of the state in "world", which it follows on its own, or give the function "adopt".', level)
    end

    simulation:refreshPose()
    for _, field in ipairs(simulation.poseFields) do
        simulation.previous[field] = simulation.currentPose[field]
        simulation.error[field] = 0
    end
    return simulation
end

-- Replaces an instance of the state in the part `part` of the world with a copy of its fields, and leaves any other value as it is.
function SimReconciler:bindPart(part, tracker, level)
    local source = self.world[part]
    if type(source) ~= 'table' then
        return
    end
    local schemaType = SchemaType.of(source)
    local decoded = tracker:refIdOf(source) ~= nil
    if schemaType ~= nil and not decoded then
        error(string.format('The part "%s" of the world is an instance of the state that the decoder has not delivered. Pass the instance of the state, such as inside "onAdd".', tostring(part)), level)
    end
    if not decoded then
        return
    end
    local fields, numeric = {}, {}
    if schemaType ~= nil then
        fields, numeric = SchemaFields.scalars(schemaType)
    end
    if #fields == 0 then
        error(string.format('The part "%s" of the world holds no numbers, strings or booleans, such as a collection. Put each item of a collection in a part of its own.', tostring(part)), level)
    end
    local mirror = {}
    for _, field in ipairs(fields) do
        mirror[field] = source[field]
    end
    self.world[part] = mirror
    local keys = {}
    for index, field in ipairs(numeric) do
        keys[index] = tostring(part) .. '.' .. field
    end
    self.bindings[#self.bindings + 1] = {source = source, mirror = mirror, fields = fields, numeric = numeric, keys = keys}
end

function SimReconciler:refreshPose()
    local current = self.currentPose
    for _, binding in ipairs(self.bindings) do
        local mirror = binding.mirror
        for index, field in ipairs(binding.numeric) do
            current[binding.keys[index]] = mirror[field]
        end
    end
    if self.readPose ~= nil then
        local pose = self.readPose(self.world)
        if not self.fieldsReady then
            for key in pairs(pose) do
                self.customFields[#self.customFields + 1] = key
            end
            table.sort(self.customFields)
        end
        for _, key in ipairs(self.customFields) do
            current[key] = pose[key]
        end
    end
    if not self.fieldsReady then
        local seen = {}
        for _, binding in ipairs(self.bindings) do
            for _, key in ipairs(binding.keys) do
                self.poseFields[#self.poseFields + 1] = key
                seen[key] = true
            end
        end
        for _, key in ipairs(self.customFields) do
            if not seen[key] then
                self.poseFields[#self.poseFields + 1] = key
            end
        end
        self.fieldsReady = true
    end
    self.poseDirty = true
end

-- Returns the numbers that the prediction overlays on the instances of the world, as `{source, fields, keys}` records.
function SimReconciler:boundRegistrations()
    local registrations = {}
    for index, binding in ipairs(self.bindings) do
        registrations[index] = {source = binding.source, fields = binding.numeric, keys = binding.keys}
    end
    return registrations
end

-- Returns one number of the pose, rendered between the last two steps with its correction.
function SimReconciler:value(key)
    self:noteRenderRead()
    if self.interpolate ~= nil then
        return self:pose()[key]
    end
    local current = self.currentPose[key] + (self.error[key] or 0)
    local previous = self.previous[key] or current
    return previous + (current - previous) * self:renderAlpha()
end

-- Returns the whole pose rendered between the last two steps, through the function `interpolate` when the options give one. The table is the same every frame.
function SimReconciler:pose()
    self:noteRenderRead()
    if not self.poseDirty then
        return self.renderPose
    end
    local alpha = self:renderAlpha()
    local from, to = self.poseFrom, self.poseTo
    for _, key in ipairs(self.poseFields) do
        from[key] = self.previous[key] or self.currentPose[key]
        to[key] = self.currentPose[key] + (self.error[key] or 0)
    end
    if self.interpolate ~= nil then
        local out = self.interpolate(from, to, alpha)
        for _, key in ipairs(self.poseFields) do
            self.renderPose[key] = out[key]
        end
    else
        for _, key in ipairs(self.poseFields) do
            self.renderPose[key] = from[key] + (to[key] - from[key]) * alpha
        end
    end
    self.poseDirty = false
    return self.renderPose
end

function SimReconciler:smoothedFields()
    return self.poseFields
end

function SimReconciler:readCurrent(key)
    return self.currentPose[key]
end

function SimReconciler:applyStep(command)
    self.step(self.context, self.world, command)
end

function SimReconciler:adoptTruth()
    for _, binding in ipairs(self.bindings) do
        local source, mirror = binding.source, binding.mirror
        for _, field in ipairs(binding.fields) do
            mirror[field] = source[field]
        end
    end
    if self.adopt ~= nil then
        self.adopt(self.world)
    end
end

function SimReconciler:refreshRender()
    self:refreshPose()
end

function SimReconciler:markDirty()
    self.poseDirty = true
end

function SimReconciler:snapshotPrevious()
    for _, key in ipairs(self.poseFields) do
        self.previous[key] = self.currentPose[key] + self.error[key]
    end
end

function SimReconciler:reseedState()
    self:adoptTruth()
    self:refreshPose()
    for _, key in ipairs(self.poseFields) do
        self.previous[key] = self.currentPose[key]
        self.error[key] = 0
    end
end

return SimReconciler
