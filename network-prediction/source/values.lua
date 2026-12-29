-- What the session does with the value of a field by its kind: it copies, compares and blends it, and carries the difference that a correction leaves on the screen until it faded.
local m = require('haylen.math')

local Values = {}

Values.kComponents = {vec2 = {'x', 'y'}, vec3 = {'x', 'y', 'z'}, quat = {'x', 'y', 'z', 'w'}, color = {'r', 'g', 'b', 'a'}}

-- The difference that counts as none for a field without a precision, as a share of its value, since it travels as a float of 32 bits.
Values.kFloatShare = 1e-5
Values.kIdentity = m.quat(0, 0, 0, 1)

-- Returns a value that a later change of the original does not reach.
function Values.copy(kind, value)
    if kind == 'vec2' or kind == 'vec3' or kind == 'quat' or kind == 'color' then
        return m[kind](value)
    end
    return value
end

-- The largest difference between the value of this player and the one of the authority that is no error of the prediction: what the rounding of the field takes away on its way.
function Values.tolerance(field)
    if field.kind == 'boolean' or field.kind == 'integer' or field.kind == 'string' then
        return 0
    end
    if field.precision then
        return field.precision * 1.5
    end
    if field.min and field.max then
        return (field.max - field.min) / 65535 * 1.5
    end
    return nil
end

function Values.isFloatNear(first, second)
    return math.abs(first - second) <= math.max(math.abs(first), math.abs(second), 1) * Values.kFloatShare
end

-- Tells whether two values of a field differ by more than a tolerance, or by more than the rounding of a float without one.
function Values.differ(kind, first, second, tolerance)
    if kind == 'boolean' or kind == 'integer' or kind == 'string' then
        return first ~= second
    end
    if kind == 'number' then
        if tolerance then
            return math.abs(first - second) > tolerance
        end
        return not Values.isFloatNear(first, second)
    end
    if kind == 'quat' and tolerance then
        return first:angleTo(second) > tolerance
    end

    local sign = kind == 'quat' and first:dot(second) < 0 and -1 or 1
    for _, component in ipairs(Values.kComponents[kind]) do
        local one, other = first[component], second[component] * sign
        if tolerance and math.abs(one - other) > tolerance or not tolerance and not Values.isFloatNear(one, other) then
            return true
        end
    end
    return false
end

-- Returns the value between two values, `from` at `0` and `to` at `1`.
function Values.blend(kind, from, to, share)
    if kind == 'quat' then
        return from:slerp(to, share)
    end
    if kind == 'color' then
        return from:lerp(to, share)
    end
    return from + (to - from) * share
end

-- Returns how far apart two values are, in the unit of the field.
function Values.distance(kind, first, second)
    if kind == 'number' then
        return math.abs(first - second)
    end
    if kind == 'quat' then
        return first:angleTo(second)
    end
    local sum = 0
    for _, component in ipairs(Values.kComponents[kind]) do
        sum = sum + (first[component] - second[component]) ^ 2
    end
    return math.sqrt(sum)
end

-- Returns what leads from the value `to` back to the value `from`, which `Values.apply` adds.
function Values.offset(kind, from, to)
    if kind == 'quat' then
        return from * to:inverse()
    end
    return from - to
end

function Values.apply(kind, value, offset)
    if kind == 'quat' then
        return offset * value
    end
    return value + offset
end

-- Returns the share `share` of an offset, from `0` to `1`.
function Values.fade(kind, offset, share)
    if kind == 'quat' then
        return Values.kIdentity:slerp(offset, share)
    end
    return offset * share
end

return Values
