-- The calls of the Audio Player plugin that run in Lua, such as a change of the mixer queue or a folder of the library, which answer like the calls that the native part serves.
local async = require('async')
local haylen = require('haylen')

local Call = {}

-- Returns what the work of a call raised as a failure `{code, message}`: a failure of the engine or of the app as it is, and any other error with the code `failed`.
function Call.failureOf(raised)
    if type(raised) == 'table' and raised.code ~= nil and raised.message ~= nil then
        return raised
    end
    return {code = 'failed', message = tostring(raised)}
end

-- Runs `work`, which may await, for the `owner` of the options and returns a promise of what it returns. The promise rejects with the failure of the work, or with the code `cancelled` once the owner ended or when the `cancel` of the options was cancelled before the work finished.
function Call.start(options, work)
    return async.promise(function()
        local cancelled = {code = 'cancelled', message = 'The call was cancelled.'}
        if options.cancel and options.cancel.cancelled then
            error(cancelled, 0)
        end

        local done, result
        local finished = haylen.spawn(function() done, result = pcall(work) end, {owner = options.owner}).promise:await()
        if not finished or (options.cancel and options.cancel.cancelled) then
            error(cancelled, 0)
        end
        if not done then
            error(Call.failureOf(result), 0)
        end
        return result
    end)
end

return Call
