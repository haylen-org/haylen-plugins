-- Lua API of the Haptic Feedback plugin, which an app loads with `require('haptic-feedback')`. It vibrates the device and plays the feedback of its haptic engine, and answers why where the device has neither.
local bridge = require('haylen.bridge')
local log = require('haylen.log')

local handle = bridge.plugin('haptic-feedback')
local hapticFeedback = {}

local kStrengths = {light = true, medium = true, heavy = true}
local kNotifications = {success = true, warning = true, error = true}

-- The sentences of the refusals that the plugin logged, once each.
local logged = {}

local function logRefusal(message)
    if logged[message] then
        return
    end

    logged[message] = true
    log.warning(message)
end

-- Feedback often plays on its own, such as on every hit, so a refusal that nothing awaits is logged once and never stops the app.
local function play(method, params)
    local promise = handle:callAsync(method, params)
    promise:catch(logRefusal)
    return promise
end

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function hapticFeedback.supported()
    return handle.native
end

-- Vibrates the device for `seconds`. Returns a promise, whose `await` gives `true` once the device vibrated, or `nil`, the reason and the failure, whose code is `unsupported` or `denied`.
function hapticFeedback.vibrateAsync(seconds)
    if type(seconds) ~= 'number' or seconds ~= seconds or seconds <= 0 or seconds == math.huge then
        error('A vibration lasts a positive number of seconds.', 2)
    end

    return play('vibrate', {seconds = seconds})
end

-- Plays the tap of a light, medium or heavy impact on the haptic engine, `'medium'` by default, such as when two objects collide.
function hapticFeedback.impactAsync(strength)
    strength = strength or 'medium'

    if not kStrengths[strength] then
        error(string.format('The strength of an impact is "light", "medium" or "heavy", not "%s".', tostring(strength)), 2)
    end

    return play('impact', {strength = strength})
end

-- Plays the light tick of a selection that changes, such as the value of a picker.
function hapticFeedback.selectionAsync()
    return play('selection', {})
end

-- Plays the feedback of a task that ended with a success, a warning or an error.
function hapticFeedback.notificationAsync(kind)
    if not kNotifications[kind] then
        error(string.format('The kind of a notification is "success", "warning" or "error", not "%s".', tostring(kind)), 2)
    end

    return play('notification', {kind = kind})
end

return hapticFeedback
