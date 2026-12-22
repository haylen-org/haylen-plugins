-- The smoothing of one field of one instance of the state: the last value that the server sent, a ring of the recent values with the times they arrived, and the state of the smoothing of its profile. A field that a controller of a rollback drives holds the controller in `bound` and keeps the slot that sampled the server before, if any, in `bound.stash`.
local Slot = {}
Slot.__index = Slot

Slot.kRingSize = 16
Slot.kGapResumeFactor = 3
Slot.kGapResumePatchFactor = 1.5
Slot.kGapResumeMax = 250

function Slot.new(instance, field, profile, angle, initial, now)
    return setmetatable({
        instance = instance,
        field = field,
        profile = profile,
        angle = angle,
        value = initial,
        auxValue = initial,
        auxTime = now,
        lerpPrevious = initial,
        head = 0,
        count = 0,
        times = {},
        values = {},
        listener = nil,
        bound = nil,
    }, Slot)
end

-- Takes a value that the server sent at `now`, on the time of the server when the clock heard it and on the local time otherwise. The interval between patches, `patchMs`, is 0 when the server announced none.
function Slot:sample(current, now, patchMs)
    if self.angle then
        local previous = self.value
        current = previous + math.atan(math.sin(current - previous), math.cos(current - previous))
    end
    local profile = self.profile
    local size = Slot.kRingSize
    local times = self.times
    local values = self.values
    local head = self.head
    local count = self.count

    -- A jump past the snap distance is a teleport, so the ring and the springs start again from it.
    if profile.snap > 0 and count > 0 and math.abs(current - self.value) > profile.snap then
        head = 0
        count = 0
        self.auxValue = current
        self.lerpPrevious = current
    end

    local lastTime = count > 0 and times[(head - 1) % size + 1] or nil
    local stamp = now
    local tickInterval = profile.tickInterval
    if tickInterval > 0 and lastTime ~= nil then
        local elapsed = now - lastTime
        local ticks = elapsed > 0 and math.max(1, math.floor(elapsed / tickInterval + 0.5)) or 1
        stamp = math.min(lastTime + ticks * tickInterval, now + tickInterval)
    end
    self.value = current

    -- A value that arrives after a long quiet gap would glide over the whole gap, so the held value is repeated just before it and the motion starts from there.
    if count >= 2 then
        local previous = (head - 1) % size
        local lastInterval = lastTime - times[(head - 2) % size + 1]
        local span = patchMs > 0 and patchMs or lastInterval
        local trigger = patchMs > 0 and Slot.kGapResumePatchFactor * patchMs or Slot.kGapResumeFactor * lastInterval
        if span > 0 and stamp - lastTime > trigger then
            times[head + 1] = stamp - math.min(span, Slot.kGapResumeMax)
            values[head + 1] = values[previous + 1]
            head = (head + 1) % size
            count = math.min(count + 1, size)
        end
    end

    times[head + 1] = stamp
    values[head + 1] = current
    self.head = (head + 1) % size
    self.count = math.min(count + 1, size)
end

-- Returns the value at the time `target` between the two values of the ring around it, holding the oldest or the newest outside them.
function Slot:interpolate(target)
    local count = self.count
    if count == 0 then
        return self.value
    end
    local size = Slot.kRingSize
    local times = self.times
    local values = self.values
    local start = (self.head - count) % size
    local newest = (start + count - 1) % size
    if count == 1 then
        return values[newest + 1]
    end
    if target <= times[start + 1] then
        return values[start + 1]
    end
    if target >= times[newest + 1] then
        return values[newest + 1]
    end

    local position = count - 2
    local physical = (start + position) % size
    while position > 0 and times[physical + 1] > target do
        position = position - 1
        physical = (physical - 1) % size
    end
    local following = (physical + 1) % size
    local fromTime = times[physical + 1]
    local span = times[following + 1] - fromTime
    if span <= 0 then
        return values[following + 1]
    end
    local fromValue = values[physical + 1]
    return fromValue + (values[following + 1] - fromValue) * (target - fromTime) / span
end

-- Returns the interpolated value at `target` through the output spring of the profile, which follows a moving input without lag and settles a jump over `lerpSmoothMs`.
function Slot:lerp(now, target)
    local raw = self:interpolate(target)
    local tau = self.profile.lerpSmoothMs
    if tau <= 0 then
        self.auxValue = raw
        self.lerpPrevious = raw
        self.auxTime = now
        return raw
    end
    local dt = now - self.auxTime
    if dt <= 0 then
        return self.auxValue
    end
    local previous = self.lerpPrevious
    local rate = dt / tau
    local trail = (raw - previous) / rate
    local value = raw - trail + (self.auxValue - previous + trail) * math.exp(-rate)
    self.auxValue = value
    self.lerpPrevious = raw
    self.auxTime = now
    return value
end

-- Returns the newest value carried forward along the slope of the recent values for up to `maxExtrapolate` milliseconds, eased over `smoothMs`.
function Slot:extrapolate(now)
    local count = self.count
    if count == 0 then
        return self.value
    end
    local profile = self.profile
    local size = Slot.kRingSize
    local start = (self.head - count) % size
    local newest = (start + count - 1) % size
    local newestTime = self.times[newest + 1]
    local newestValue = self.values[newest + 1]
    local raw = newestValue
    if count > 1 then
        local back = (start + count - 1 - (count >= 3 and 2 or 1)) % size
        local dt = newestTime - self.times[back + 1]
        if dt > 0 then
            local slope = (newestValue - self.values[back + 1]) / dt
            local ahead = math.min(math.max(now - newestTime, 0), profile.maxExtrapolate)
            raw = newestValue + slope * ahead
        end
    end
    return self:ease(now, raw, profile.smoothMs)
end

-- Returns the value eased toward the newest value of the server over `smoothMs`.
function Slot:damped(now)
    local tau = self.profile.smoothMs
    local frame = now - self.auxTime
    self.auxTime = now
    if frame > 0 then
        local rate = tau > 0 and 1 - math.exp(-frame / tau) or 1
        self.auxValue = self.auxValue + (self.value - self.auxValue) * rate
    end
    return self.auxValue
end

function Slot:ease(now, raw, tau)
    local frame = now - self.auxTime
    self.auxTime = now
    if tau <= 0 then
        self.auxValue = raw
        return raw
    end
    if frame > 0 then
        self.auxValue = self.auxValue + (raw - self.auxValue) * (1 - math.exp(-frame / tau))
    end
    return self.auxValue
end

return Slot
