-- The prediction of a room: it smooths the fields of the instances of the state between the patches of the server, by interpolation, extrapolation, easing or reckoning, so what the app draws moves at the rate of its frames and not of the patches, and it drives the rollbacks of what this client predicts, whose fields then read through them. Every time is in milliseconds. The prediction owns every listener that it adds to the state, which end with `dispose()` or once nothing refers to the prediction. The names and the arguments are those of `Predict` of the official SDK.
local log = require('haylen.log')
local RoomClock = require('colyseus.room-clock')
local SchemaType = require('colyseus.schema.schema-type')
local InputHandle = require('colyseus.input.input-handle')
local Attachment = require('colyseus.predict.attachment')
local ConfirmOn = require('colyseus.predict.confirm-on')
local PredictedEventChannel = require('colyseus.predict.predicted-event-channel')
local PredictedSpawns = require('colyseus.predict.predicted-spawns')
local Reckoning = require('colyseus.predict.reckoning')
local Reconciler = require('colyseus.predict.reconciler')
local SchemaFields = require('colyseus.predict.schema-fields')
local SimReconciler = require('colyseus.predict.sim-reconciler')
local Slot = require('colyseus.predict.slot')

local Predict = {}
Predict.__index = Predict

Predict.kModes = {lerp = true, extrapolate = true, damped = true, reckon = true, raw = true}
Predict.kFieldModes = {lerp = true, extrapolate = true, damped = true}
Predict.kSmoothingOptions = {mode = true, delay = true, smoothMs = true, maxExtrapolate = true, tickInterval = true, snap = true, clock = true, renderPresent = true, name = true, diagnostics = true}
Predict.kReckonOptions = {mode = true, step = true, smoothMs = true, substep = true, snap = true, clock = true, renderPresent = true, name = true, diagnostics = true}
Predict.kRawOptions = {mode = true, clock = true, renderPresent = true, name = true, diagnostics = true}
Predict.kReconcilerOptions = {input = true, step = true, fields = true, smoothMs = true, snap = true, stepMs = true, stepSeconds = true, subSteps = true, warnOnDivergence = true, onReconcile = true}
Predict.kSimOptions = {input = true, world = true, step = true, adopt = true, pose = true, interpolate = true, smoothMs = true, snap = true, stepMs = true, stepSeconds = true, subSteps = true, warnOnDivergence = true, onReconcile = true}
Predict.kDefaultsOptions = {mode = true, delay = true, smoothMs = true, maxExtrapolate = true, tickInterval = true, snap = true, step = true, substep = true}
Predict.kFieldOptions = {mode = true, delay = true, smoothMs = true, maxExtrapolate = true, tickInterval = true, snap = true, angle = true}
Predict.kReckonConfig = {mode = true, fields = true, step = true, substep = true, snap = true, smoothMs = true, angle = true, snapshot = true}
Predict.kSteppedOptions = {fields = true, step = true, forwardMs = true, elapsedMs = true, smoothMs = true, substep = true, snap = true, snapshot = true}
Predict.kEventOptions = {uniqueBy = true, ttlMs = true, cooldownMs = true, graceTicks = true, label = true, confirmOn = true, onPredict = true, onConfirm = true, onReject = true, onUnpredicted = true}
Predict.kSpawnsOptions = {owned = true, correlate = true, spawnTime = true, step = true, ttl = true, data = true, fields = true, smoothMs = true, substep = true, onReject = true}
Predict.kNumberOptions = {delay = true, smoothMs = true, maxExtrapolate = true, tickInterval = true, snap = true, warnOnDivergence = true, cooldownMs = true}
Predict.kPositiveOptions = {substep = true, stepMs = true, stepSeconds = true}
Predict.kFunctionOptions = {step = true, snapshot = true, adopt = true, pose = true, interpolate = true, uniqueBy = true, owned = true, spawnTime = true, ttl = true, data = true, forwardMs = true, elapsedMs = true, onReconcile = true, onPredict = true, onConfirm = true, onReject = true, onUnpredicted = true}
Predict.kBooleanOptions = {renderPresent = true, angle = true, diagnostics = true}
Predict.kStringOptions = {name = true, label = true}
Predict.kMaxStepsPerFrame = 5
Predict.kSmoothing = {delay = 100, smoothMs = 50, maxExtrapolate = 200, tickInterval = 0, snap = 0}
Predict.kReckon = {smoothMs = 50, substep = 16, snap = 0}
Predict.noInputWarned = false

-- Makes the prediction of the state that `callbacks` follow, with the room it belongs to or `nil` for a decoder, as the README describes.
function Predict.new(callbacks, room, options)
    options = Predict.checkOptions(options, nil, 'colyseus.Predict.get', 4)
    local mode = options.mode or 'lerp'
    local known = mode == 'reckon' and Predict.kReckonOptions or mode == 'raw' and Predict.kRawOptions or Predict.kSmoothingOptions
    Predict.checkOptions(options, known, 'colyseus.Predict.get', 4)
    local smoothing = mode ~= 'reckon' and mode ~= 'raw'
    local defaults = Predict.kSmoothing
    local reckon = Predict.kReckon
    local predict = setmetatable({
        callbacks = callbacks,
        tracker = callbacks.tracker,
        room = room,
        clock = options.clock or (room ~= nil and room.clock or nil),
        renderPresent = options.renderPresent ~= false,
        name = options.name or (room ~= nil and room.name or 'predict'),
        diagnostics = options.diagnostics == true,
        mode = mode,
        defaults = nil,
        profiles = {},
        profileKeys = {},
        reckonDefaults = {
            step = mode == 'reckon' and options.step or nil,
            smoothMs = mode == 'reckon' and options.smoothMs or reckon.smoothMs,
            substep = mode == 'reckon' and options.substep or reckon.substep,
            snap = mode == 'reckon' and options.snap or reckon.snap,
        },
        slots = {},
        reckonings = {},
        attachments = {},
        boundProfile = {mode = 'bound'},
        driven = {},
        fixedStepMs = nil,
        stepAccumulator = 0,
        lastFrameTime = nil,
        renderTime = 0,
        disposed = false,
    }, Predict)
    predict.defaults = predict:addProfile(
        mode,
        smoothing and options.delay or defaults.delay,
        smoothing and options.smoothMs or defaults.smoothMs,
        smoothing and options.smoothMs or 0,
        smoothing and options.maxExtrapolate or defaults.maxExtrapolate,
        smoothing and options.tickInterval or defaults.tickInterval,
        smoothing and options.snap or defaults.snap,
        nil)
    if room ~= nil and room.inputState == nil and options.clock == nil and not Predict.noInputWarned then
        Predict.noInputWarned = true
        log.warning(string.format('The Colyseus room "%s" declares no input, so its clock never hears the time of the server and the prediction smooths on the local time. A room on the server declares an input with "defineInput".', room.name))
    end
    return predict
end

-- Checks a table of options against the keys it may hold, or only its type when `known` is `nil`, and the type of each value, raising at the caller `level` levels up.
function Predict.checkOptions(options, known, name, level)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), level)
    end
    if known == nil then
        return options
    end
    for key, value in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', level)
        end
        if key == 'mode' and not Predict.kModes[value] then
            error(string.format('The option "mode" of "%s" is "lerp", "extrapolate", "damped", "reckon" or "raw", not "%s".', name, tostring(value)), level)
        elseif Predict.kPositiveOptions[key] and (type(value) ~= 'number' or value <= 0) then
            error(string.format('The option "%s" of "%s" is a number above 0, not %s.', key, name, tostring(value)), level)
        elseif key == 'subSteps' and (math.type(value) ~= 'integer' or value < 1) then
            error(string.format('The option "subSteps" of "%s" is a whole number from 1, not %s.', name, tostring(value)), level)
        elseif key == 'graceTicks' and (math.type(value) ~= 'integer' or value < 0) then
            error(string.format('The option "graceTicks" of "%s" is a whole number from 0, not %s.', name, tostring(value)), level)
        elseif key == 'ttlMs' and type(value) ~= 'function' and (type(value) ~= 'number' or value < 0) then
            error(string.format('The option "ttlMs" of "%s" is a number of milliseconds from 0 or a function of the round trip, not %s.', name, tostring(value)), level)
        elseif key == 'correlate' and value ~= 'fifo' and type(value) ~= 'function' then
            error(string.format('The option "correlate" of "%s" is "fifo" or a function, not %s.', name, tostring(value)), level)
        elseif Predict.kStringOptions[key] and type(value) ~= 'string' then
            error(string.format('The option "%s" of "%s" is a string, not a %s.', key, name, type(value)), level)
        elseif Predict.kNumberOptions[key] and (type(value) ~= 'number' or value < 0) then
            error(string.format('The option "%s" of "%s" is a number of milliseconds from 0, not %s.', key, name, tostring(value)), level)
        elseif Predict.kFunctionOptions[key] and type(value) ~= 'function' then
            error(string.format('The option "%s" of "%s" is a function, not a %s.', key, name, type(value)), level)
        elseif Predict.kBooleanOptions[key] and type(value) ~= 'boolean' then
            error(string.format('The option "%s" of "%s" is a boolean, not a %s.', key, name, type(value)), level)
        end
    end
    return options
end

-- Adds a profile of smoothing, or returns the profile with the same settings and label, so the fields of one group share it.
function Predict:addProfile(mode, delay, smoothMs, lerpSmoothMs, maxExtrapolate, tickInterval, snap, label)
    local key = string.format('%s|%s|%s|%s|%s|%s|%s|%s', label or '', mode, delay, smoothMs, lerpSmoothMs, maxExtrapolate, tickInterval, snap)
    if label ~= nil and self.profileKeys[key] ~= nil then
        return self.profileKeys[key]
    end
    local profile = {mode = mode, delay = delay, smoothMs = smoothMs, lerpSmoothMs = lerpSmoothMs, maxExtrapolate = maxExtrapolate, tickInterval = tickInterval, snap = snap, label = label}
    self.profiles[#self.profiles + 1] = profile
    if label ~= nil then
        self.profileKeys[key] = profile
    end
    return profile
end

-- Returns the profile of a group of fields, whose settings fall back on the defaults of the prediction as they are now.
function Predict:groupProfile(options, label)
    local defaults = self.defaults
    return self:addProfile(
        options.mode or self.mode,
        options.delay or defaults.delay,
        options.smoothMs or defaults.smoothMs,
        options.smoothMs or defaults.lerpSmoothMs,
        options.maxExtrapolate or defaults.maxExtrapolate,
        options.tickInterval or defaults.tickInterval,
        options.snap or defaults.snap,
        label)
end

-- Changes the defaults of the prediction, which the fields that follow the defaults take at once, as the README describes.
function Predict:setDefaults(options)
    options = Predict.checkOptions(options, Predict.kDefaultsOptions, 'predict:setDefaults', 3)
    local defaults = self.defaults
    local reckon = self.reckonDefaults
    if options.mode ~= nil then
        self.mode = options.mode
        defaults.mode = options.mode
    end
    defaults.delay = options.delay or defaults.delay
    if options.smoothMs ~= nil then
        defaults.smoothMs = options.smoothMs
        defaults.lerpSmoothMs = options.smoothMs
        reckon.smoothMs = options.smoothMs
    end
    defaults.maxExtrapolate = options.maxExtrapolate or defaults.maxExtrapolate
    defaults.tickInterval = options.tickInterval or defaults.tickInterval
    if options.snap ~= nil then
        defaults.snap = options.snap
        reckon.snap = options.snap
    end
    reckon.step = options.step or reckon.step
    reckon.substep = options.substep or reckon.substep
end

function Predict:checkAlive(name, level)
    if self.disposed then
        error(string.format('The prediction was disposed, so "%s" cannot run.', name), level)
    end
end

function Predict:checkInstance(instance, name, level)
    if SchemaType.of(instance) == nil or self.tracker:refIdOf(instance) == nil then
        error(string.format('The method "%s" takes an instance of the state that the decoder delivered, not a %s. Attach an item of a collection inside "onAdd".', name, type(instance)), level)
    end
end

-- Smooths the fields of `instance` that `config` names, as the README describes, and returns the function that detaches it.
function Predict:attach(instance, config)
    self:checkAlive('predict:attach', 3)
    self:checkInstance(instance, 'predict:attach', 3)
    local group = self:newGroup('(attach)', config, 'predict:attach', 4)
    self:attachPlan(instance, self:planFor(group, instance, true, 4))
    return function()
        self:detach(instance)
    end
end

-- Attaches every item that the collection `key` of `parent`, or of the root state without it, holds and adds, and detaches every item it removes, as the README describes.
function Predict:attachAll(first, second, third)
    self:checkAlive('predict:attachAll', 3)
    local parent, key, config = first, second, third
    if type(first) == 'string' then
        parent, key, config = self.callbacks.decoder.state, first, second
    end
    if type(key) ~= 'string' then
        error(string.format('The method "predict:attachAll" takes the name of a collection of the state, not a %s.', type(key)), 2)
    end
    local group = self:newGroup(key, config, 'predict:attachAll', 4)
    local attachment = Attachment.new(self)
    self.attachments[attachment] = true
    -- The prediction owns the listeners, which end with it.
    attachment.addListener = self.callbacks:onAdd(parent, key, function(child)
        if SchemaType.of(child) == nil then
            error(string.format('The items of "%s" are no instances of the state, so a prediction cannot attach them.', key), 0)
        end
        self:attachPlan(child, self:planFor(group, child, false, 0))
        attachment.children[child] = true
    end, {owner = self})
    attachment.removeListener = self.callbacks:onRemove(parent, key, function(child)
        attachment.children[child] = nil
        self:detach(child)
    end, {owner = self})
    return attachment
end

-- Makes a group of fields from the settings of `attach` or `attachAll`, whose plan each type of instance adapts to the fields it has.
function Predict:newGroup(label, config, name, level)
    if type(config) ~= 'table' then
        error(string.format('The settings of "%s" are a table, not a %s.', name, type(config)), level)
    end
    local group = {label = label, config = config, reckon = false, fields = {}, plans = {}, basePlan = nil}
    if type(config.fields) == 'table' and config.fields[1] ~= nil then
        group.reckon = true
        Predict.checkOptions(config, Predict.kReckonConfig, name, level + 1)
        for index, field in ipairs(config.fields) do
            if type(field) ~= 'string' then
                error(string.format('The item %d of "fields" of "%s" is the name of a field, not a %s.', index, name, type(field)), level)
            end
            group.fields[index] = field
        end
    else
        for field, value in pairs(config) do
            if type(field) ~= 'string' then
                error(string.format('The settings of "%s" name fields of the state, not a %s.', name, type(field)), level)
            end
            local options = value
            if type(value) == 'string' then
                options = {mode = value}
            end
            Predict.checkOptions(options, Predict.kFieldOptions, name, level + 1)
            if options.mode ~= nil and not Predict.kFieldModes[options.mode] then
                error(string.format('The mode of the field "%s" is "lerp", "extrapolate" or "damped", not "%s".', field, tostring(options.mode)), level)
            end
            group.fields[#group.fields + 1] = field
        end
        table.sort(group.fields)
    end
    group.basePlan = self:buildPlan(config, group.reckon, group.fields, label, name, level + 1)
    return group
end

-- Returns the plan of a group for the type of `child`, which leaves out the fields that its type lacks, or raises when `strict`.
function Predict:planFor(group, child, strict, level)
    local schemaType = SchemaType.of(child)
    local plan = group.plans[schemaType]
    if plan ~= nil then
        return plan
    end
    local kept = {}
    for _, field in ipairs(group.fields) do
        local numeric, exists = SchemaFields.isNumeric(child, field)
        if exists and not numeric then
            error(string.format('The field "%s" of the state holds no number, so a prediction cannot follow it.', field), level)
        elseif exists then
            kept[#kept + 1] = field
        elseif strict then
            error(string.format('The instance of the state has no field "%s".', field), level)
        end
    end
    if #kept == #group.fields then
        plan = group.basePlan
    else
        local config = {}
        if group.reckon then
            for key, value in pairs(group.config) do
                config[key] = value
            end
            config.fields = kept
        else
            for _, field in ipairs(kept) do
                config[field] = group.config[field]
            end
        end
        plan = self:buildPlan(config, group.reckon, kept, group.label .. ':' .. schemaType.id, nil, level)
    end
    group.plans[schemaType] = plan
    return plan
end

-- Builds the plan of a group: the profile of each field and, for reckoning, its step and settings.
function Predict:buildPlan(config, reckon, fields, label, name, level)
    local plan = {label = label, reckon = false, fieldProfiles = {}}
    if not reckon then
        for _, field in ipairs(fields) do
            local value = config[field]
            local options = type(value) == 'string' and {mode = value} or value
            plan.fieldProfiles[#plan.fieldProfiles + 1] = {field = field, profile = self:groupProfile(options, label), angle = options.angle}
        end
        return plan
    end

    local mode = config.mode or self.mode
    local defaults = self.reckonDefaults
    local step = config.step or defaults.step
    if mode == 'reckon' and step == nil then
        error(string.format('The mode "reckon" of "%s" needs a "step" function, in its settings or in the options of "colyseus.Predict.get".', name), level)
    end
    local profile = self:groupProfile({mode = mode, snap = config.snap, smoothMs = config.smoothMs}, label)
    for _, field in ipairs(fields) do
        plan.fieldProfiles[#plan.fieldProfiles + 1] = {field = field, profile = profile, angle = config.angle}
    end
    if mode == 'reckon' then
        plan.reckon = true
        plan.fields = fields
        plan.step = step
        plan.smoothMs = config.smoothMs or defaults.smoothMs
        plan.substep = config.substep or defaults.substep
        plan.snap = config.snap or defaults.snap
        plan.snapshot = config.snapshot
    end
    return plan
end

-- Follows the fields of a plan on `instance`, with the reckoning run ahead by `forward()` milliseconds, or by the age of the last state of the server without it, and at the time of the server that `elapsed()` returns, or the present time of the prediction without it.
function Predict:attachPlan(instance, plan, forward, elapsed)
    if plan.reckon then
        local present = self:presentFunction()
        local clock = self.clock
        if forward == nil and present ~= nil then
            forward = function()
                local stamp = clock:lastServerTime()
                return stamp > 0 and math.max(0, present() - stamp) or 0
            end
        end
        self.reckonings[instance] = Reckoning.new(instance, plan.fields, {
            step = plan.step,
            substep = plan.substep,
            snapshot = plan.snapshot,
            forward = forward or function()
                return 0
            end,
            elapsed = elapsed or present or RoomClock.now,
            smoothMs = plan.smoothMs,
            snap = plan.snap,
        })
    end
    for _, entry in ipairs(plan.fieldProfiles) do
        self:trackSlot(instance, entry.field, entry.profile, entry.angle == true)
    end
end

-- Returns the function of the present time of the server, the smooth render time of the clock unless the option `renderPresent` is `false`, or `nil` without a clock.
function Predict:presentFunction()
    local clock = self.clock
    if clock == nil then
        return nil
    end
    if self.renderPresent and clock.renderNow ~= nil then
        return function()
            return clock:renderNow()
        end
    end
    return function()
        return clock:serverNow()
    end
end

-- Smooths one number field of `instance` with the options of a field of `attach`, and returns the function that stops it, as the low-level `track` of the SDK.
function Predict:track(instance, field, options)
    self:checkAlive('predict:track', 3)
    self:checkInstance(instance, 'predict:track', 3)
    options = Predict.checkOptions(options, Predict.kFieldOptions, 'predict:track', 3)
    if options.mode ~= nil and not Predict.kFieldModes[options.mode] then
        error(string.format('The option "mode" of "predict:track" is "lerp", "extrapolate" or "damped", not "%s".', tostring(options.mode)), 2)
    end
    local numeric, exists = SchemaFields.isNumeric(instance, field)
    if not exists then
        error(string.format('The instance of the state has no field "%s".', tostring(field)), 2)
    elseif not numeric then
        error(string.format('The field "%s" of the state holds no number, so a prediction cannot follow it.', field), 2)
    end
    self:trackSlot(instance, field, self:groupProfile(options, '(track)'), options.angle == true)
    return function()
        self:untrack(instance, field)
    end
end

-- Reckons `instance` forward with the `step` of the app, as the low-level `trackStepped` of the SDK, and returns the function that stops it. The option `forwardMs()` gives how far ahead to reckon and `elapsedMs()` the time of the server that the step reads.
function Predict:trackStepped(instance, options)
    self:checkAlive('predict:trackStepped', 3)
    self:checkInstance(instance, 'predict:trackStepped', 3)
    if type(options) ~= 'table' then
        error(string.format('The options of "predict:trackStepped" are a table, not a %s.', type(options)), 2)
    end
    Predict.checkOptions(options, Predict.kSteppedOptions, 'predict:trackStepped', 3)
    Predict.checkFieldList(options.fields, 'predict:trackStepped', 3)
    if type(options.step) ~= 'function' then
        error(string.format('The option "step" of "predict:trackStepped" is a function, not a %s.', type(options.step)), 2)
    end
    local config = {mode = 'reckon', fields = options.fields, step = options.step, smoothMs = options.smoothMs, substep = options.substep, snap = options.snap, snapshot = options.snapshot}
    local group = self:newGroup('(stepped)', config, 'predict:trackStepped', 4)
    self:attachPlan(instance, self:planFor(group, instance, true, 4), options.forwardMs, options.elapsedMs)
    return function()
        self:detach(instance)
    end
end

-- Follows a field with a profile. A field that a rollback drives keeps the new slot aside, which samples the server until the rollback ends.
function Predict:trackSlot(instance, field, profile, angle)
    local existing = self.slots[instance] and self.slots[instance][field]
    local boundOver = existing and existing.bound
    if boundOver ~= nil then
        self:freeStash(boundOver)
    elseif existing ~= nil then
        self:untrack(instance, field)
    end
    local slot = Slot.new(instance, field, profile, angle, instance[field] or 0, RoomClock.now())
    if boundOver ~= nil then
        boundOver.stash = slot
    else
        self:slotsOf(instance)[field] = slot
    end
    slot.listener = self.callbacks:listen(instance, field, function(current)
        self:sample(slot, current)
    end, {owner = self})
end

-- Takes a value of the server, stamped with the time of the server of its patch while the clock heard the server and with the local time otherwise. A field that the server removes keeps its last value.
function Predict:sample(slot, current)
    if type(current) ~= 'number' then
        return
    end
    local clock = self.clock
    local serverTime = clock ~= nil and clock:lastServerTime() or 0
    local now = serverTime > 0 and serverTime or RoomClock.now()
    slot:sample(current, now, clock ~= nil and clock:patchInterval() or 0)
end

function Predict:untrack(instance, field)
    local slots = self.slots[instance]
    local slot = slots and slots[field]
    if slot == nil then
        return
    end
    if slot.bound ~= nil then
        self:freeStash(slot.bound)
        return
    end
    slot.listener:disconnect()
    self:removeSlot(instance, field)
end

function Predict:slotsOf(instance)
    local slots = self.slots[instance]
    if slots == nil then
        slots = {}
        self.slots[instance] = slots
    end
    return slots
end

function Predict:removeSlot(instance, field)
    local slots = self.slots[instance]
    slots[field] = nil
    if next(slots) == nil then
        self.slots[instance] = nil
    end
end

function Predict:freeStash(bound)
    if bound.stash ~= nil then
        bound.stash.listener:disconnect()
        bound.stash = nil
    end
end

-- Stops smoothing every field of `instance`, whose fields then read as the server sent them, and stops overlaying the rollbacks of its fields.
function Predict:detach(instance)
    local slots = self.slots[instance]
    if slots ~= nil then
        local fields = {}
        for field in pairs(slots) do
            fields[#fields + 1] = field
        end
        for _, field in ipairs(fields) do
            local bound = slots[field].bound
            if bound ~= nil then
                self:freeStash(bound)
                self:removeSlot(instance, field)
            else
                self:untrack(instance, field)
            end
        end
    end
    self.reckonings[instance] = nil
end

-- Takes the time of the frame, which every value of the frame reads, and the local time without it, advances every rollback, event and spawn, and returns how many fixed steps of the rollbacks are due, which the app sends as that many inputs.
function Predict:tick(now)
    if now == nil then
        now = RoomClock.now()
    elseif type(now) ~= 'number' then
        error(string.format('The time of "predict:tick" is a number of milliseconds, not a %s.', type(now)), 2)
    end
    self.renderTime = now
    local steps = 0
    local stepMs = self.fixedStepMs
    if stepMs ~= nil then
        local dt = self.lastFrameTime == nil and 0 or now - self.lastFrameTime
        self.stepAccumulator = self.stepAccumulator + dt
        steps = math.floor(self.stepAccumulator / stepMs)
        -- After a hitch the backlog is dropped, so a slow frame never sends a burst of inputs.
        if steps > Predict.kMaxStepsPerFrame then
            self.stepAccumulator = 0
            steps = Predict.kMaxStepsPerFrame
        else
            self.stepAccumulator = self.stepAccumulator - steps * stepMs
        end
    end
    self.lastFrameTime = now

    -- The loop reaches only the parts that existed before it, since a step or a listener may add more.
    local driven = self.driven
    local count = #driven
    for index = 1, count do
        local part = driven[index]
        if not part.dead then
            if part.tick ~= nil then
                part:tick(now)
            end
            if part.prune ~= nil then
                part:prune()
            end
        end
    end
    local live = 0
    for index = 1, #driven do
        local part = driven[index]
        if not part.dead then
            live = live + 1
            driven[live] = part
        end
    end
    for index = #driven, live + 1, -1 do
        driven[index] = nil
    end
    return steps
end

-- Paces the fixed steps that `tick` returns by the step of the first rollback, and warns about a rollback of another step.
function Predict:adoptFixedStep(stepMs)
    if self.fixedStepMs == nil then
        self.fixedStepMs = stepMs
        self.stepAccumulator = 0
        self.lastFrameTime = nil
    elseif math.abs(self.fixedStepMs - stepMs) > 1e-6 then
        log.warning(string.format('A rollback steps every %g milliseconds while the prediction paces its steps every %g, and "predict:tick" paces one rate. Make a prediction for each rate.', stepMs, self.fixedStepMs))
    end
end

-- Makes the rollback of one instance of the state, such as the player of this client, as the README describes.
function Predict:reconciler(instance, options)
    self:checkAlive('predict:reconciler', 3)
    if type(instance) ~= 'table' then
        error(string.format('The method "predict:reconciler" takes an instance of the state, not a %s.', type(instance)), 2)
    end
    options = self:checkRollbackOptions(options, Predict.kReconcilerOptions, 'predict:reconciler')
    if options.fields ~= nil then
        Predict.checkFieldList(options.fields, 'predict:reconciler', 3)
    end
    local reconciler = Reconciler.new(instance, options, self.diagnostics, self.clock, 3)
    self:drive(reconciler, options.input)
    return reconciler
end

-- Makes the rollback of a simulation of the app, such as a physics world, as the README describes.
function Predict:sim(options)
    self:checkAlive('predict:sim', 3)
    options = self:checkRollbackOptions(options, Predict.kSimOptions, 'predict:sim')
    if type(options.world) ~= 'table' then
        error(string.format('The option "world" of "predict:sim" is a table, not a %s.', type(options.world)), 2)
    end
    local simulation = SimReconciler.new(options, self.tracker, self.diagnostics, self.clock, 3)
    self:drive(simulation, options.input)
    return simulation
end

-- Checks the options of a rollback, whose `input` and `step` it needs, raising at the caller of the factory.
function Predict:checkRollbackOptions(options, known, name)
    options = Predict.checkOptions(options, known, name, 4)
    if getmetatable(options.input) ~= InputHandle then
        error(string.format('The option "input" of "%s" is the input of the room, from "room:input()".', name), 3)
    end
    if type(options.step) ~= 'function' then
        error(string.format('The option "step" of "%s" is a function, not a %s.', name, type(options.step)), 3)
    end
    return options
end

function Predict.checkFieldList(fields, name, level)
    if type(fields) ~= 'table' then
        error(string.format('The option "fields" of "%s" is a list of names of fields, not a %s.', name, type(fields)), level)
    end
    for index, field in ipairs(fields) do
        if type(field) ~= 'string' then
            error(string.format('The item %d of "fields" of "%s" is the name of a field, not a %s.', index, name, type(field)), level)
        end
    end
end

-- Makes a channel of events that the client shows before the server confirms them, as the README describes.
function Predict:defineEvent(options)
    self:checkAlive('predict:defineEvent', 3)
    options = Predict.checkOptions(options, Predict.kEventOptions, 'predict:defineEvent', 3)
    if options.confirmOn ~= nil then
        ConfirmOn.check(options.confirmOn, self.room, 3)
    end
    local channel = PredictedEventChannel.new(options, self.clock)
    if options.confirmOn ~= nil then
        channel.listeners = ConfirmOn.wire(self.callbacks, channel, options.confirmOn, self.room)
    end
    self.driven[#self.driven + 1] = channel
    return channel
end

-- Makes the spawns of the collection `key` of the root state, which the client shows before the server adds their items, as the README describes.
function Predict:spawns(key, options)
    self:checkAlive('predict:spawns', 3)
    if type(key) ~= 'string' then
        error(string.format('The method "predict:spawns" takes the name of a collection of the root state, not a %s.', type(key)), 2)
    end
    options = Predict.checkOptions(options, Predict.kSpawnsOptions, 'predict:spawns', 3)
    local group = nil
    if options.fields ~= nil then
        Predict.checkFieldList(options.fields, 'predict:spawns', 3)
        if options.step == nil then
            error('The "fields" of "predict:spawns" reckon the added items with "step", which the options lack.', 2)
        end
        group = self:newGroup(key, {mode = 'reckon', fields = options.fields, step = options.step, smoothMs = options.smoothMs or 0, substep = options.substep}, 'predict:spawns', 3)
    end
    local spawns = PredictedSpawns.new(options, self.clock)
    local reckoned = {}
    local addListener = self.callbacks:onAdd(key, function(server)
        spawns:handleAdd(server)
        if group == nil or reckoned[server] then
            return
        end
        reckoned[server] = true
        self:attachPlan(server, self:planFor(group, server, false, 0), self:spawnForward(spawns:entryFor(server).leadMs))
    end, {owner = spawns})
    local removeListener = self.callbacks:onRemove(key, function(server)
        if reckoned[server] then
            reckoned[server] = nil
            self:detach(server)
        end
        spawns:handleRemove(server)
    end, {owner = spawns})
    spawns.listeners = {addListener, removeListener, {
        disconnect = function()
            for server in pairs(reckoned) do
                self:detach(server)
            end
            reckoned = {}
        end,
    }}
    if group ~= nil then
        spawns.reader = function(server, field)
            return self:value(server, field)
        end
    end
    self.driven[#self.driven + 1] = spawns
    return spawns
end

-- Returns the function of how far to reckon an added item: the age of the last state of the server plus how far its spawn led the server.
function Predict:spawnForward(lead)
    local clock = self.clock
    if clock == nil then
        return function()
            return math.max(0, lead)
        end
    end
    return function()
        local stamp = clock:lastServerTime()
        local age = stamp > 0 and math.max(0, clock:serverNow() - stamp) or 0
        return math.max(0, age + lead)
    end
end

-- Paces and advances a rollback, binds the delay that the input stamps to the delay of the prediction and overlays the numbers that the rollback drives on the fields of the state.
function Predict:drive(controller, input)
    self:adoptFixedStep(controller.stepMs)
    input:bindRenderDelay(function()
        return self.defaults.delay
    end)
    local registrations = {}
    for _, registration in ipairs(controller:boundRegistrations()) do
        if #registration.fields > 0 and self.tracker:refIdOf(registration.source) ~= nil then
            registration.slots = self:registerBound(controller, registration.source, registration.fields, registration.keys)
            registrations[#registrations + 1] = registration
        end
    end
    if #registrations > 0 then
        controller:onDisposed(function()
            for _, registration in ipairs(registrations) do
                self:unregisterBound(registration)
            end
        end)
    end
    self.driven[#self.driven + 1] = controller
end

-- Lets a rollback drive the fields of `source`, whose slots of smoothing stay aside, still sampling the server, until the rollback ends.
function Predict:registerBound(controller, source, fields, keys)
    local slots = self:slotsOf(source)
    local added = {}
    for index, field in ipairs(fields) do
        local existing = slots[field]
        local stash = existing
        if existing ~= nil and existing.bound ~= nil then
            log.warning(string.format('The field "%s" of the state is already driven by a rollback, and the newer rollback drives it now.', field))
            stash = existing.bound.stash
        end
        local slot = Slot.new(source, field, self.boundProfile, false, source[field] or 0, 0)
        slot.bound = {controller = controller, key = keys[index], stash = stash}
        slots[field] = slot
        added[index] = slot
    end
    return added
end

function Predict:unregisterBound(registration)
    local source = registration.source
    for index, field in ipairs(registration.fields) do
        local slot = registration.slots[index]
        local slots = self.slots[source]
        if slots ~= nil and slots[field] == slot then
            if slot.bound.stash ~= nil then
                slots[field] = slot.bound.stash
            else
                self:removeSlot(source, field)
            end
        end
    end
end

-- Returns the smoothed value of a field, or the value of the server for a field that the prediction does not follow.
function Predict:value(instance, field)
    local slots = self.slots[instance]
    local slot = slots and slots[field]
    if slot == nil then
        return instance[field]
    end
    return Predict.kComputers[slot.profile.mode](self, slot)
end

-- Returns the value of a field at the time `time` of the server, which a reckoned field runs to and every other field reads as `value` does.
function Predict:valueAt(instance, field, time)
    local slots = self.slots[instance]
    local slot = slots and slots[field]
    if slot == nil then
        return instance[field]
    end
    if slot.profile.mode ~= 'reckon' then
        return Predict.kComputers[slot.profile.mode](self, slot)
    end
    local reckoning = self.reckonings[instance]
    local position = reckoning and reckoning.positions[field]
    if position == nil then
        return slot.value
    end
    return reckoning:reckonAt(time, self:baseTime())[position]
end

-- Writes the values of `fields` of an instance into `out`, or a new table, and returns it.
function Predict:read(instance, fields, out)
    out = out or {}
    for _, field in ipairs(fields) do
        out[field] = self:value(instance, field)
    end
    return out
end

-- Writes the values of `fields` of an instance at the time `time` of the server into `out`, or a new table, and returns it, reckoning the instance once.
function Predict:readAt(instance, fields, time, out)
    out = out or {}
    local slots = self.slots[instance]
    local reckoned
    for _, field in ipairs(fields) do
        local slot = slots and slots[field]
        if slot == nil then
            out[field] = instance[field]
        elseif slot.profile.mode ~= 'reckon' then
            out[field] = Predict.kComputers[slot.profile.mode](self, slot)
        else
            local reckoning = self.reckonings[instance]
            local position = reckoning and reckoning.positions[field]
            if position == nil then
                out[field] = slot.value
            else
                reckoned = reckoned or reckoning:reckonAt(time, self:baseTime())
                out[field] = reckoned[position]
            end
        end
    end
    return out
end

-- Returns the time of the server of the last state, or `nil` without a clock.
function Predict:baseTime()
    local clock = self.clock
    return clock ~= nil and clock:lastServerTime() or nil
end

function Predict:computeLerp(slot)
    local now = self.renderTime
    local delay = slot.profile.delay
    local clock = self.clock
    local target = now - delay
    if clock ~= nil and clock:lastServerTime() > 0 then
        target = clock:serverNow() - delay - clock:smoothedRtt() / 2
    end
    return slot:lerp(now, target)
end

function Predict:computeExtrapolate(slot)
    return slot:extrapolate(self.renderTime)
end

function Predict:computeDamped(slot)
    return slot:damped(self.renderTime)
end

function Predict:computeReckon(slot)
    local reckoning = self.reckonings[slot.instance]
    if reckoning == nil or reckoning.positions[slot.field] == nil then
        return slot.value
    end
    return reckoning:apply(slot.field, self.renderTime, self:baseTime())
end

function Predict:computeRaw(slot)
    return slot.value
end

function Predict.computeBound(_, slot)
    local bound = slot.bound
    return bound.controller:value(bound.key)
end

Predict.kComputers = {
    lerp = Predict.computeLerp,
    extrapolate = Predict.computeExtrapolate,
    damped = Predict.computeDamped,
    reckon = Predict.computeReckon,
    raw = Predict.computeRaw,
    bound = Predict.computeBound,
}

-- Stops every smoothing, rollback and listener of the prediction.
function Predict:dispose()
    if self.disposed then
        return
    end
    local attachments = {}
    for attachment in pairs(self.attachments) do
        attachments[#attachments + 1] = attachment
    end
    for _, attachment in ipairs(attachments) do
        attachment:disconnect()
    end
    local instances = {}
    for instance in pairs(self.slots) do
        instances[#instances + 1] = instance
    end
    for instance in pairs(self.reckonings) do
        if self.slots[instance] == nil then
            instances[#instances + 1] = instance
        end
    end
    for _, instance in ipairs(instances) do
        self:detach(instance)
    end
    local driven = self.driven
    self.driven = {}
    for _, part in ipairs(driven) do
        part:dispose()
    end
    self.disposed = true
end

return Predict
