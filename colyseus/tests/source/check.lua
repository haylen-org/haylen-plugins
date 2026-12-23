-- The checks of the tests, which raise a sentence that says what a test expected, and the waits, which fail once their bound passes.
local timer = require('haylen.timer')

local Check = {}

-- The seconds that a wait lasts at most, and those between two looks at what it waits for.
Check.kBound = 5
Check.kInterval = 0.01

function Check.that(condition, message)
    if not condition then
        error(message, 2)
    end
end

function Check.equal(actual, expected, what)
    if actual ~= expected or math.type(actual) ~= math.type(expected) then
        error(string.format('%s is "%s", not "%s".', what, tostring(actual), tostring(expected)), 2)
    end
end

-- Checks a list of values, or anything whose length and positions read as those of one.
function Check.list(actual, expected, what)
    Check.equal(#actual, #expected, 'The length of ' .. what)
    for position, value in ipairs(expected) do
        Check.equal(actual[position], value, string.format('The item %d of %s', position, what))
    end
end

-- Returns the value of a promise, or fails with its failure.
function Check.value(promise, what)
    local value, message = promise:await()
    if value == nil then
        error(what .. ' failed. ' .. tostring(message), 2)
    end
    return value
end

-- Returns the failure of a promise, which has to fail with the code `code`.
function Check.failure(promise, code, what)
    local value, message, failure = promise:await()
    if value ~= nil then
        error(what .. ' did not fail.', 2)
    end
    local actual = type(failure) == 'table' and failure.code or nil
    if actual ~= code then
        error(string.format('%s failed with the code "%s", not "%s". %s', what, tostring(actual), code, tostring(message)), 2)
    end
    return failure
end

-- Waits until `ready` returns a value that is neither `nil` nor `false`, for `bound` seconds at most, and returns it.
function Check.wait(ready, what, bound)
    bound = bound or Check.kBound
    for _ = 1, bound / Check.kInterval do
        local value = ready()
        if value then
            return value
        end
        timer.waitAsync(Check.kInterval):await()
    end
    error(string.format('%s did not come within %d seconds.', what, bound), 2)
end

-- Collects the messages of a type of a room and returns a function that waits for the next one.
function Check.messages(room, messageType)
    local received = {}
    local read = 0
    room:onMessage(messageType, function(payload)
        received[#received + 1] = {payload = payload}
    end)
    return function()
        read = read + 1
        return Check.wait(function()
            return received[read]
        end, string.format('The message "%s"', tostring(messageType))).payload
    end
end

return Check
