-- The rollback that a reconciler and a simulation share: it steps the prediction once for every input that the app sends, and when the server acknowledges an input whose result differs from the prediction, it takes the state of the server, replays every input that the server has not processed yet and fades the difference to what showed over `smoothMs`. A controller renders between its last two steps by the time of the frame, so it moves at the rate of the frames.
local signal = require('haylen.signal')
local Diagnostics = require('colyseus.predict.diagnostics')
local Drift = require('colyseus.predict.drift')
local MemoStore = require('colyseus.predict.memo-store')
local StepContext = require('colyseus.predict.step-context')

local RollbackController = {}

RollbackController.kEvents = {reconcile = true, destroy = true}
RollbackController.kListenOptions = {owner = true}
RollbackController.replayDepth = 0

-- Sets up the shared part of a controller from the options of its factory, raising at the caller `level` levels up.
function RollbackController.init(controller, options, diagnostics, clock, level)
    local input = options.input
    local stepMs = options.stepMs or input.stepMs or (options.stepSeconds and options.stepSeconds * 1000)
    if stepMs == nil then
        error('The fixed step of the simulation is unknown. The room on the server sets it with "setFixedTimestep" or "setTimestep", or the options give "stepMs" or "stepSeconds", since a wrong step makes every replay diverge.', level)
    end
    local dt = options.stepSeconds or input.stepSeconds or stepMs / 1000
    controller.input = input
    controller.clock = clock
    controller.diagnostics = diagnostics
    controller.smoothMs = options.smoothMs or input.patchRate or 50
    controller.snap = options.snap or 0
    controller.stepMs = stepMs
    controller.warnTolerance = options.warnOnDivergence
    controller.lastCorrection = {}
    controller.lastCorrectionMag = 0
    controller.reconcileSeq = 0
    controller.drift = Drift.new()
    controller.error = {}
    controller.previous = {}
    controller.renderedBefore = {}
    controller.lastTick = -1
    controller.lastAcked = input.lastProcessed
    controller.lastEpoch = input.epoch
    controller.replayFrom = 0
    -- Only the inputs sent after the controller exists are predicted, since the earlier ones belong to what ran before.
    controller.predictedSeq = input.sentCount
    controller.catching = false
    controller.renderAccumulator = 0
    controller.tickSeq = 0
    controller.clampedReadTick = -1
    controller.warnedStaleRead = false
    controller.memos = MemoStore.new(diagnostics)
    controller.context = StepContext.new(controller, dt, stepMs, options.subSteps or input.subSteps or 1)
    controller.destroyed = false
    controller.signals = {reconcile = signal.newSignal(), destroy = signal.newSignal()}
    controller.sendConnection = input:onSend(function()
        controller:catchUp()
    end, {owner = controller})
end

-- Reads the properties that every controller shares, or `nil` for another key.
function RollbackController.property(controller, key)
    if key == 'pendingCount' then
        return rawget(controller, 'input').pendingCount
    end
    return nil
end

-- Advances the controller to the time of the frame `now`: it follows a reset of the input, reconciles the newest acknowledgment of the server and fades the corrections.
function RollbackController:tick(now)
    self.tickSeq = self.tickSeq + 1
    local dt = self.lastTick < 0 and 0 or now - self.lastTick
    self.lastTick = now
    -- The render clock grows by the time of the frame, and every step consumes one step of it, so a pause holds the render at the last step.
    if dt > 0 and self.stepMs > 0 then
        self.renderAccumulator = self.renderAccumulator + dt
    end

    -- A reset of the input numbers the inputs again, so it runs before the acknowledgment is read.
    local epoch = self.input.epoch
    if epoch ~= self.lastEpoch then
        self.lastEpoch = epoch
        self:reset()
    end
    local acked = self.input.lastProcessed
    if acked > self.lastAcked then
        self.lastAcked = acked
        self:reconcile(acked)
    end
    self:markDirty()

    if dt <= 0 then
        return
    end
    local rate = self.smoothMs <= 0 and 1 or 1 - math.exp(-dt / self.smoothMs)
    local errors = self.error
    for _, field in ipairs(self:smoothedFields()) do
        errors[field] = errors[field] - errors[field] * rate
    end
end

-- Returns how far the render is between the last two steps, from 0 to 1.
function RollbackController:renderAlpha()
    if self.stepMs <= 0 then
        return 1
    end
    return math.min(math.max(self.renderAccumulator / self.stepMs, 0), 1)
end

-- Notes a read of a value whose render clock is a whole step ahead, which tells that the inputs of the frame were not sent yet.
function RollbackController:noteRenderRead()
    if self.catching or self.stepMs <= 0 or self.renderAccumulator < self.stepMs then
        return
    end
    self.clampedReadTick = self.tickSeq
end

-- Steps the prediction for every input sent since the last one it predicted.
function RollbackController:catchUp()
    local sent = self.input.sentCount
    if self.predictedSeq >= sent or self.catching then
        return
    end
    if self.clampedReadTick == self.tickSeq and not self.warnedStaleRead then
        self.warnedStaleRead = true
        Diagnostics.warnReadBeforeSend()
    end
    self.catching = true
    self.context.isReplay = false
    for seq = self.predictedSeq + 1, sent do
        local command = self.input:at(seq)
        if command ~= nil then
            self:snapshotPrevious()
            self:runStep(seq, command)
            self:refreshRender()
            -- One step of the render clock is consumed and kept within one step, which drops the whole steps that a pause or a hitch piled up.
            local accumulator = self.renderAccumulator - self.stepMs
            if accumulator < 0 then
                accumulator = 0
            elseif accumulator >= self.stepMs then
                accumulator = math.fmod(accumulator, self.stepMs)
            end
            self.renderAccumulator = accumulator
        end
        self.predictedSeq = seq
    end
    self.catching = false
end

function RollbackController:runStep(seq, command)
    local context = self.context
    context.tick = seq
    local stamped = self.input:reckonTimeAt(seq)
    context.lagCompActive = stamped > 0
    if stamped > 0 then
        context.reckonTime = stamped
    else
        context.reckonTime = self.clock ~= nil and self.clock:serverNow() or 0
    end
    self:applyStep(command)
end

-- Takes the state of the server for the input `acked`, replays the inputs after it and rebases the corrections, so what shows does not jump.
function RollbackController:reconcile(acked)
    local watched = self.warnTolerance ~= nil or self.diagnostics
    local fields = self:smoothedFields()
    if self:truthMatchesAt(acked) then
        if watched then
            for _, field in ipairs(fields) do
                self.lastCorrection[field] = 0
            end
            self.lastCorrectionMag = 0
            self.drift:update(0)
        end
        self:finishReconcile(acked)
        return
    end

    local renderedBefore = self.renderedBefore
    for _, field in ipairs(fields) do
        renderedBefore[field] = self:readCurrent(field) + self.error[field]
    end
    self:adoptTruth()
    self:replay(math.max(acked, self.replayFrom))
    self:refreshRender()
    self.predictedSeq = self.input.sentCount

    local hard = self.smoothMs <= 0
    local measure = watched or self.snap > 0
    local magnitude = 0
    for _, field in ipairs(fields) do
        local correction = renderedBefore[field] - self:readCurrent(field)
        self.error[field] = hard and 0 or correction
        if measure then
            magnitude = math.max(magnitude, math.abs(correction))
        end
        if watched then
            self.lastCorrection[field] = correction
        end
    end

    -- A correction past the snap distance is a teleport, so every field jumps to it and the render starts from there.
    local popped = self.snap > 0 and magnitude > self.snap
    if popped then
        for _, field in ipairs(fields) do
            self.error[field] = 0
            self.previous[field] = self:readCurrent(field)
        end
    end
    if watched then
        self.lastCorrectionMag = magnitude
        if not popped then
            self.drift:update(magnitude)
            if self.warnTolerance ~= nil and Drift.classify(self.drift, self.warnTolerance) == 'diverging' then
                Diagnostics.warnDivergence(acked, self.lastCorrection, self.drift.ema, self.warnTolerance)
            end
        end
    end
    self:finishReconcile(acked)
end

-- Replays the inputs after `from` that the input still keeps, with the steps marked as replays.
function RollbackController:replay(from)
    local context = self.context
    context.isReplay = true
    self.catching = true
    RollbackController.replayDepth = RollbackController.replayDepth + 1
    local ok, failure = pcall(self.replaySteps, self, from)
    RollbackController.replayDepth = RollbackController.replayDepth - 1
    self.catching = false
    if not ok then
        error(failure, 0)
    end
end

function RollbackController:replaySteps(from)
    for seq = from + 1, self.input.sentCount do
        local command = self.input:at(seq)
        if command ~= nil then
            self:runStep(seq, command)
        end
    end
end

function RollbackController:finishReconcile(acked)
    self.reconcileSeq = self.reconcileSeq + 1
    self.memos:prune(acked)
    self.signals.reconcile:emit(acked)
end

-- Starts again from the state of the server and forgets the inputs sent before, as after a respawn. A reset of the input, such as a reconnection, resets the controller on its own.
function RollbackController:reset()
    self:reseedState()
    self.drift:reset()
    self.replayFrom = self.input.sentCount
    self.predictedSeq = self.input.sentCount
    self.lastAcked = self.input.lastProcessed
    self.renderAccumulator = 0
    self.memos:clear()
    self:markDirty()
end

-- Listens to `reconcile`, which tells the number of each input that the server acknowledged, or to `destroy`, and returns its `Connection`.
function RollbackController:on(event, listener, options)
    local listeners = self.signals[event]
    if listeners == nil then
        error(string.format('A rollback has no event "%s". Its events are "reconcile" and "destroy".', tostring(event)), 2)
    end
    if type(listener) ~= 'function' then
        error(string.format('The listener of "controller:on" is a function, not a %s.', type(listener)), 2)
    end
    if options ~= nil and type(options) ~= 'table' then
        error(string.format('The options of "controller:on" are a table, not a %s.', type(options)), 2)
    end
    for key in pairs(options or {}) do
        if not RollbackController.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    return listeners:connect(listener, {owner = options and options.owner})
end

-- Stops the controller, whose fields then read through the smoothing of the prediction again.
function RollbackController:destroy()
    if self.destroyed then
        return
    end
    self.destroyed = true
    self.sendConnection:disconnect()
    self.signals.destroy:emit()
    self.signals.destroy:clear()
    self.signals.reconcile:clear()
end

function RollbackController.truthMatchesAt()
    return false
end

function RollbackController.refreshRender()
end

function RollbackController.markDirty()
end

return RollbackController
