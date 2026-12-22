-- The drift of a rollback: how far the corrections of the server move the prediction, as a rolling average in `ema` and a decaying peak in `peak`, which tell a prediction that matches the server from one that jitters or diverges.
local Drift = {}
Drift.__index = Drift

Drift.kAlpha = 0.1
Drift.kPeakDecay = 0.9
Drift.kFloatNoise = 1e-3

function Drift.new()
    return setmetatable({ema = 0, peak = 0}, Drift)
end

function Drift:update(magnitude)
    self.ema = self.ema + (magnitude - self.ema) * Drift.kAlpha
    self.peak = math.max(magnitude, self.peak * Drift.kPeakDecay)
end

function Drift:reset()
    self.ema = 0
    self.peak = 0
end

-- Returns `diverging` while the average drift reaches the tolerance, `jitter` while only its peak does, and `matched` otherwise. A tolerance below the noise of floats takes the noise instead.
function Drift.classify(drift, tolerance)
    local floor = (tolerance ~= nil and tolerance > Drift.kFloatNoise) and tolerance or Drift.kFloatNoise
    if drift.ema >= floor then
        return 'diverging'
    end
    if drift.peak >= floor then
        return 'jitter'
    end
    return 'matched'
end

return Drift
