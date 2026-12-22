-- The reckoning of the fields of one instance: from the last state of the server, a step function runs the instance forward to the present on a copy, in substeps, and the result is smoothed, so the fields show where the instance is now and not where it was when the server sent it. A new state of the server rebases the result, and the difference to what showed decays over `smoothMs`, so a correction never jumps.
local SchemaType = require('colyseus.schema.schema-type')
local SchemaFields = require('colyseus.predict.schema-fields')

local Reckoning = {}
Reckoning.__index = Reckoning

Reckoning.kMaxFrame = 100

-- Makes the reckoning of `fields` of `instance`. The settings hold the `step`, the `substep` in milliseconds, the `snapshot` function or `nil`, the functions `forward` and `elapsed`, which return the milliseconds to run ahead and the time at the end of the run, `smoothMs` and `snap`.
function Reckoning.new(instance, fields, settings)
    local count = #fields
    local reckoning = setmetatable({
        instance = instance,
        fields = fields,
        positions = {},
        names = SchemaFields.names(SchemaType.of(instance)),
        scratch = {},
        step = settings.step,
        substep = settings.substep,
        snapshot = settings.snapshot,
        forward = settings.forward,
        elapsed = settings.elapsed,
        smoothMs = settings.smoothMs,
        snap = settings.snap,
        smoothed = {},
        out = {},
        valueOut = {},
        offset = {},
        outPrevious = {},
        frameVelocity = {},
        lastBaseTime = nil,
        lastApplyTime = nil,
    }, Reckoning)
    for position = 1, count do
        local field = fields[position]
        reckoning.positions[field] = position
        reckoning.smoothed[position] = instance[field] or 0
        reckoning.out[position] = 0
        reckoning.valueOut[position] = 0
        reckoning.offset[position] = 0
        reckoning.outPrevious[position] = 0
        reckoning.frameVelocity[position] = 0
    end
    return reckoning
end

-- Runs a copy of the instance forward by `forward` milliseconds that end at the time `endElapsed`, and writes its fields into `out`.
function Reckoning:advance(forward, out, endElapsed)
    local instance = self.instance
    local state
    if self.snapshot ~= nil then
        state = self.snapshot(instance)
    else
        state = self.scratch
        for _, name in ipairs(self.names) do
            state[name] = instance[name]
        end
    end
    local step = self.step
    local substep = self.substep
    local remaining = forward
    local elapsed = endElapsed - forward
    while remaining > 0 do
        local stepMs = math.min(remaining, substep)
        elapsed = elapsed + stepMs
        step(state, stepMs / 1000, elapsed)
        remaining = remaining - stepMs
    end
    for position, field in ipairs(self.fields) do
        out[position] = state[field] or 0
    end
end

-- Returns the value of `field` at the render time `now`, given the time of the last state of the server, `baseTime`, or `nil` without a clock. The first field read in a frame runs the reckoning for every field of the instance.
function Reckoning:apply(field, now, baseTime)
    if self.lastApplyTime ~= now then
        self:update(now, baseTime)
    end
    return self.smoothed[self.positions[field]]
end

function Reckoning:update(now, baseTime)
    local out = self.out
    local smoothed = self.smoothed
    local offset = self.offset
    local count = #self.fields
    self:advance(self.forward(), out, self.elapsed())

    if self.lastApplyTime == nil or self.smoothMs <= 0 then
        for position = 1, count do
            offset[position] = 0
            smoothed[position] = out[position]
        end
    elseif baseTime ~= nil then
        local frame = math.max(0, math.min(now - self.lastApplyTime, Reckoning.kMaxFrame))
        local velocity = self.frameVelocity
        if baseTime ~= self.lastBaseTime and self.lastBaseTime ~= nil then
            -- A new state of the server moved the base, so the offset keeps what showed, carried by the motion of the last frame, and then decays.
            local snap = self.snap
            for position = 1, count do
                local difference = smoothed[position] + velocity[position] * frame - out[position]
                offset[position] = (snap > 0 and math.abs(difference) > snap) and 0 or difference
            end
        elseif frame > 0 then
            local outPrevious = self.outPrevious
            for position = 1, count do
                velocity[position] = (out[position] - outPrevious[position]) / frame
            end
        end
        local decay = math.exp(-frame / self.smoothMs)
        for position = 1, count do
            offset[position] = offset[position] * decay
            smoothed[position] = out[position] + offset[position]
        end
    else
        local frame = math.max(0, math.min(now - self.lastApplyTime, Reckoning.kMaxFrame))
        local rate = 1 - math.exp(-frame / self.smoothMs)
        for position = 1, count do
            smoothed[position] = smoothed[position] + (out[position] - smoothed[position]) * rate
        end
    end

    local outPrevious = self.outPrevious
    for position = 1, count do
        outPrevious[position] = out[position]
    end
    self.lastBaseTime = baseTime
    self.lastApplyTime = now
end

-- Reckons every field to the time `time` of the server from the last state of the server at `baseTime`, without touching the smoothing, and returns the values by the positions of `reckoning.positions`.
function Reckoning:reckonAt(time, baseTime)
    local forward = baseTime ~= nil and math.max(0, time - baseTime) or 0
    self:advance(forward, self.valueOut, time)
    return self.valueOut
end

return Reckoning
