-- What every step of a rollback receives as `ctx`: the fixed step `dt` in seconds and `dtMs`, the number of the input in `tick`, the substeps of the physics in `subSteps`, `subDt` and `subDtMs`, whether the step is a replay in `isReplay`, the time of the server that the input stamped or the estimate of now in `reckonTime`, whether the server rewinds for the input in `lagCompActive`, and the methods `memo` and `predict`.
local StepContext = {}
StepContext.__index = StepContext

function StepContext.new(controller, dt, dtMs, subSteps)
    return setmetatable({
        controller = controller,
        dt = dt,
        dtMs = dtMs,
        tick = 0,
        subSteps = subSteps,
        subDt = dt / subSteps,
        subDtMs = dtMs / subSteps,
        isReplay = false,
        reckonTime = 0,
        lagCompActive = false,
    }, StepContext)
end

-- Returns what `compute()` returns in the live step and the same value in every replay of the step, as `ctx:memo(compute)` with one value for each step or `ctx:memo(key, compute)` with one for each key.
function StepContext:memo(key, compute)
    if compute == nil then
        key, compute = '', key
    end
    if type(key) ~= 'string' or type(compute) ~= 'function' then
        error('The method "ctx:memo" takes an optional key and a function that computes the value.', 2)
    end
    return self.controller.memos:run(self.tick, self.isReplay, key, compute)
end

-- Predicts an event of a channel of `predict:defineEvent` in the live step, which a replay never predicts again, and which waits until the server processed the input of the step.
function StepContext:predict(channel, payload)
    if type(channel) ~= 'table' or channel.predictFromSim == nil then
        error('The method "ctx:predict" takes a channel of "predict:defineEvent".', 2)
    end
    if not self.isReplay then
        channel:predictFromSim(self.tick, payload, self.controller.input)
    end
end

return StepContext
