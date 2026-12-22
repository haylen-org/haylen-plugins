-- The rollback of one instance of the state, such as the player of this client: a copy of its fields in `state`, which the `step` of the app moves for every input that the app sends, and which takes the state of the server and replays the inputs that the server has not processed yet whenever the server disagrees. Its numbers read through `value`, rendered between the last two steps.
local SchemaType = require('colyseus.schema.schema-type')
local Diagnostics = require('colyseus.predict.diagnostics')
local RollbackController = require('colyseus.predict.rollback-controller')
local SchemaFields = require('colyseus.predict.schema-fields')

local Reconciler = setmetatable({}, {__index = RollbackController})

function Reconciler.__index(self, key)
    local value = RollbackController.property(self, key)
    if value ~= nil then
        return value
    end
    return Reconciler[key]
end

-- Makes the reconciler of `instance` from the options of `predict:addReconciler`, raising at the caller `level` levels up.
function Reconciler.new(instance, options, diagnostics, clock, level)
    local explicit = options.fields
    local fields = explicit
    if fields == nil then
        local schemaType = SchemaType.of(instance)
        fields = schemaType and SchemaFields.scalars(schemaType) or {}
        if #fields == 0 then
            error('A reconciler needs "fields", since its instance has no field of numbers, strings or booleans of the state to follow. Pass an instance of the state, or list "fields".', level)
        end
    end
    local reconciler = setmetatable({
        instance = instance,
        fields = fields,
        numericFields = {},
        state = {},
        step = options.step,
        wireRounding = {},
        history = {},
        historySeq = {},
        historySize = options.input.replayBufferSize,
        historyOn = #fields > 0,
        undeclared = nil,
        stepView = nil,
    }, Reconciler)
    RollbackController.init(reconciler, options, diagnostics, clock, level + 1)

    for index, field in ipairs(fields) do
        local value = instance[field]
        reconciler.state[field] = value
        if type(value) == 'number' then
            local numeric = reconciler.numericFields
            numeric[#numeric + 1] = field
            reconciler.previous[field] = value
            reconciler.error[field] = 0
        elseif type(value) ~= 'boolean' then
            -- Only numbers and booleans compare with the history, so a string turns the shortcut of a matching step off.
            reconciler.historyOn = false
        end
        reconciler.wireRounding[index] = SchemaFields.wireRounding(instance, field)
    end

    if explicit ~= nil and diagnostics and SchemaType.of(instance) ~= nil then
        local declared = {}
        for _, field in ipairs(fields) do
            declared[field] = true
        end
        local undeclared = {}
        for _, field in ipairs((SchemaFields.scalars(SchemaType.of(instance)))) do
            if not declared[field] then
                undeclared[field] = true
            end
        end
        if next(undeclared) ~= nil then
            reconciler.undeclared = undeclared
        end
    end
    return reconciler
end

-- Returns the number of a field rendered between the last two steps with its correction, or the value of a field that holds no number.
function Reconciler:value(field)
    self:noteRenderRead()
    local current = self.state[field]
    if type(current) ~= 'number' then
        return current
    end
    local smoothed = current + (self.error[field] or 0)
    local previous = self.previous[field] or smoothed
    return previous + (smoothed - previous) * self:renderAlpha()
end

-- Returns the numbers that the prediction overlays on the instance, as `{source, fields, keys}` records.
function Reconciler:boundRegistrations()
    return {{source = self.instance, fields = self.numericFields, keys = self.numericFields}}
end

function Reconciler:smoothedFields()
    return self.numericFields
end

function Reconciler:readCurrent(field)
    return self.state[field]
end

function Reconciler:applyStep(command)
    local state = self.state
    if self.undeclared ~= nil then
        state = self:undeclaredView()
    end
    self.step(self.context, state, command)
    if not self.historyOn then
        return
    end

    -- The result of each step stays in a ring, so an acknowledgment whose state matches it skips the replay.
    local seq = self.context.tick
    local slot = seq % self.historySize
    local count = #self.fields
    local base = slot * count
    for index, field in ipairs(self.fields) do
        self.history[base + index] = Reconciler.toScalar(self.state[field])
    end
    self.historySeq[slot] = seq
end

-- Returns a view of the state that warns once for each field that the step reads or writes and the `fields` of the reconciler leave out.
function Reconciler:undeclaredView()
    if self.stepView ~= nil then
        return self.stepView
    end
    local state = self.state
    local undeclared = self.undeclared
    local warned = {}
    local check = function(verb, field)
        if undeclared[field] and not warned[field] then
            warned[field] = true
            Diagnostics.warnUndeclaredField(verb, field)
        end
    end
    self.stepView = setmetatable({}, {
        __index = function(_, field)
            check('read', field)
            return state[field]
        end,
        __newindex = function(_, field, value)
            check('wrote', field)
            state[field] = value
        end,
        __pairs = function()
            return next, state, nil
        end,
    })
    return self.stepView
end

function Reconciler.toScalar(value)
    if type(value) == 'number' then
        return value
    elseif type(value) == 'boolean' then
        return value and 1 or 0
    end
    return 0 / 0
end

function Reconciler:truthMatchesAt(acked)
    if not self.historyOn then
        return false
    end
    local slot = acked % self.historySize
    if self.historySeq[slot] ~= acked then
        return false
    end
    local base = slot * #self.fields
    local instance = self.instance
    for index, field in ipairs(self.fields) do
        if self.wireRounding[index](self.history[base + index]) ~= Reconciler.toScalar(instance[field]) then
            return false
        end
    end
    return true
end

function Reconciler:snapshotPrevious()
    for _, field in ipairs(self.numericFields) do
        self.previous[field] = self.state[field] + self.error[field]
    end
end

function Reconciler:adoptTruth()
    local instance = self.instance
    for _, field in ipairs(self.fields) do
        self.state[field] = instance[field]
    end
end

function Reconciler:reseedState()
    self:adoptTruth()
    for _, field in ipairs(self.numericFields) do
        self.previous[field] = self.state[field]
        self.error[field] = 0
    end
    self.historySeq = {}
end

return Reconciler
