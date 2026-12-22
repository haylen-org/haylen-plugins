-- The clock of a room, which estimates the time of the server and the round trip from the times that the server stamps on its messages for the inputs of the room. Every time is in milliseconds, as the server counts them from the start of the room, and the local time is the wall clock of the device in milliseconds.
local datetime = require('datetime')

local RoomClock = {}
RoomClock.__index = RoomClock

RoomClock.kAlpha = 0.1
RoomClock.kRenderTau = 250
RoomClock.kRenderSnap = 250
RoomClock.kRttOutlier = 4
RoomClock.kJitterGain = 1 / 16
RoomClock.kJitterStall = 4
RoomClock.kRttGateFactor = 1.2
RoomClock.kRttGateWindow = 10000
RoomClock.kRttGateWarmup = 30
RoomClock.kRenderStall = 100

function RoomClock.new()
    local clock = setmetatable({renderTau = RoomClock.kRenderTau, floorTimes = {}, floorValues = {}, patchIntervalValue = 0}, RoomClock)
    clock:reset()
    return clock
end

-- Returns the local time in milliseconds.
function RoomClock.now()
    return datetime.now():millis()
end

-- Returns the estimate of the time of the server now.
function RoomClock:serverNow()
    return RoomClock.now() + self.offset
end

-- Returns the time of the server that a smooth render follows: it runs at the pace of the local clock and slews toward the estimate, and jumps to it only when the two are far apart.
function RoomClock:renderNow()
    local target = self:serverNow()
    if self.renderTau <= 0 then
        return target
    end
    local now = RoomClock.now()
    if self.renderTime == 0 then
        self.renderTime = target
        self.renderAt = now
        return self.renderTime
    end
    local elapsed = math.min(now - self.renderAt, RoomClock.kRenderStall)
    if elapsed < 0.5 then
        return self.renderTime
    end
    self.renderAt = now
    self.renderTime = self.renderTime + elapsed
    if math.abs(target - self.renderTime) > RoomClock.kRenderSnap then
        self.renderTime = target
        return self.renderTime
    end
    self.renderTime = self.renderTime + (target - self.renderTime) * (1 - math.exp(-elapsed / self.renderTau))
    return self.renderTime
end

-- Sets how fast `renderNow` slews toward the estimate, in milliseconds, where 0 follows the estimate at once.
function RoomClock:setRenderTau(milliseconds)
    self.renderTau = milliseconds > 0 and milliseconds or 0
end

function RoomClock:rtt()
    return self.lastRtt
end

function RoomClock:smoothedRtt()
    return self.smoothed
end

function RoomClock:jitter()
    return self.jitterValue
end

function RoomClock:lastServerTime()
    return self.serverTime
end

function RoomClock:patchInterval()
    return self.patchIntervalValue
end

function RoomClock:setPatchInterval(milliseconds)
    self.patchIntervalValue = milliseconds > 0 and milliseconds or 0
end

-- Takes the time of the server of a message and the round trip of the input that it acknowledges, or -1 without one.
function RoomClock:sample(serverNow, rttSample)
    local now = RoomClock.now()
    local alpha = RoomClock.kAlpha
    local interval = self.patchIntervalValue
    if self.lastReceived >= 0 and interval > 0 then
        local gap = now - self.lastReceived
        local multiple = math.floor(gap / interval + 0.5)
        if multiple >= 1 and multiple <= RoomClock.kJitterStall then
            self.jitterValue = self.jitterValue + (math.abs(gap - multiple * interval) - self.jitterValue) * RoomClock.kJitterGain
        end
    end
    self.lastReceived = now
    self.serverTime = serverNow

    -- A round trip far above the smoothed one comes from a stall, so it measures neither the round trip nor the offset.
    if rttSample < 0 or (self.smoothed > 0 and rttSample > self.smoothed * RoomClock.kRttOutlier) then
        rttSample = -1
    end
    local offsetSample = rttSample >= 0 and serverNow + rttSample / 2 - now or serverNow - now
    if not self.hasOffset then
        self.offset = offsetSample
        self.hasOffset = true
        if rttSample >= 0 then
            self:pushRttFloor(rttSample, now)
            self.offsetCount = 1
        end
    elseif rttSample >= 0 then
        local floor = self:pushRttFloor(rttSample, now)
        local warming = self.offsetCount < RoomClock.kRttGateWarmup
        self.offsetCount = self.offsetCount + 1
        if warming or rttSample <= floor * RoomClock.kRttGateFactor then
            self.offset = self.offset * (1 - alpha) + offsetSample * alpha
        end
    end

    if rttSample >= 0 then
        self.lastRtt = rttSample
        if not self.hasRtt then
            self.smoothed = rttSample
            self.hasRtt = true
        else
            self.smoothed = self.smoothed * (1 - alpha) + rttSample * alpha
        end
    end
end

-- Keeps the lowest round trip of the last ten seconds, which the offset trusts most.
function RoomClock:pushRttFloor(rttSample, now)
    local times = self.floorTimes
    local values = self.floorValues
    while #values > 0 and values[#values] >= rttSample do
        values[#values] = nil
        times[#times] = nil
    end
    values[#values + 1] = rttSample
    times[#times + 1] = now
    local cutoff = now - RoomClock.kRttGateWindow
    while #times > 0 and times[1] < cutoff do
        table.remove(times, 1)
        table.remove(values, 1)
    end
    return values[1]
end

-- Forgets every sample, while the patch interval and the slew of the render stay.
function RoomClock:reset()
    self.offset = 0
    self.hasOffset = false
    self.offsetCount = 0
    self.lastRtt = 0
    self.smoothed = 0
    self.hasRtt = false
    self.jitterValue = 0
    self.lastReceived = -1
    self.serverTime = 0
    self.floorTimes = {}
    self.floorValues = {}
    self.renderTime = 0
    self.renderAt = 0
end

return RoomClock
