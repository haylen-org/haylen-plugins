-- The warnings of a rollback that point at a mistake of the app: a value read before the inputs of its frame, a memo that two calls of one step share, and a prediction whose simulation disagrees with the server.
local log = require('haylen.log')
local RoomClock = require('colyseus.room-clock')

local Diagnostics = {}

Diagnostics.kDivergenceInterval = 1000
Diagnostics.lastDivergenceWarning = nil

function Diagnostics.warnReadBeforeSend()
    log.warning('A predicted value was read before the inputs of its frame were sent, so it is one step behind and stutters on late frames. Send the inputs that "predict:tick" counts right after it, before anything reads "value" or "pose", and read "state" or "world" for the logic of the game.')
end

function Diagnostics.warnMemoCollision(tick, key)
    if key == '' then
        log.warning(string.format('Two calls of "ctx:memo" without a key ran in the step of the input %d, and they share one value on a replay. Give each call a key of its own.', tick))
    else
        log.warning(string.format('The call "ctx:memo" with the key "%s" ran twice in the step of the input %d, and both share one value on a replay. Give each call a key of its own, with the index of a loop for a memo in a loop.', key, tick))
    end
end

-- Warns at most once a second that the prediction diverges, naming the field that the last correction moved most.
function Diagnostics.warnDivergence(acked, lastCorrection, ema, tolerance)
    local now = RoomClock.now()
    if Diagnostics.lastDivergenceWarning ~= nil and now - Diagnostics.lastDivergenceWarning < Diagnostics.kDivergenceInterval then
        return
    end
    Diagnostics.lastDivergenceWarning = now
    local worst = nil
    local worstSize = -1
    for field, correction in pairs(lastCorrection) do
        if math.abs(correction) > worstSize then
            worst = field
            worstSize = math.abs(correction)
        end
    end
    local delta = worst ~= nil and lastCorrection[worst] or ema
    log.warning(string.format('The prediction diverges from the server at the input %d: its drift is %.3f, at or above the tolerance %s, and the field "%s" was off by %.3f. The simulations of the client and the server most likely differ, by their step, their constants, a step function that they do not share or an input that the server skipped.', acked, ema, tostring(tolerance), tostring(worst), delta))
end

-- Warns once that a step of a reconciler read or wrote a field of the state that its `fields` leave out, which no replay restores.
function Diagnostics.warnUndeclaredField(verb, field)
    log.warning(string.format('A step %s the field "%s", which the "fields" of its reconciler leave out, so no replay restores it and the prediction drifts. Add "%s" to "fields", or leave "fields" out to follow every field.', verb, field, field))
end

return Diagnostics
