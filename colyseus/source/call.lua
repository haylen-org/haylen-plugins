-- An asynchronous call of the plugin whose work runs on events, such as a join that waits for its socket, with its deadline in milliseconds as every time of the plugin. Its promise settles with the value or the failure that the work hands it, or fails with the code `timeout` once its deadline passes and with the code `cancelled` when its owner ends or its cancellation cancels first, and in both cases the work stops through `abort`. Every failure has the shape `{code, message, data}`.
local async = require('async')
local timer = require('haylen.timer')

local Call = {}
Call.__index = Call

Call.kOptions = {owner = true, cancel = true, timeout = true}

-- Makes a call named `name` in its messages, whose work `abort(code)` stops.
function Call.new(name, abort)
    local ended, settle = async.deferred()
    return setmetatable({name = name, ended = ended, settle = settle, outcome = nil, abort = abort}, Call)
end

-- Reads the option `timeout` of a call, a number of milliseconds above 0, or its default, raising at the caller `level` levels up.
function Call.timeout(options, default, name, level)
    local timeout = options.timeout
    if timeout == nil then
        return default
    end
    if type(timeout) ~= 'number' or timeout ~= timeout or timeout <= 0 or timeout == math.huge then
        error(string.format('The option "timeout" of "%s" is a number of milliseconds above 0.', name), level)
    end
    return timeout
end

function Call:resolve(value)
    self:settleWith({value = value})
end

function Call:reject(code, message, data)
    self:settleWith({failure = {code = code, message = message, data = data}})
end

-- Returns whether the call has its value or its failure.
function Call:isSettled()
    return self.outcome ~= nil
end

-- Keeps the first outcome of the work and wakes the coroutine that waits for it, since the promise of `async.deferred` carries no value.
function Call:settleWith(outcome)
    if self:isSettled() then
        return
    end
    self.outcome = outcome
    self.settle()
end

-- Returns what a protected call raised as a failure `{code, message}`: a failure of the engine or of the plugin as it is, and an error of the app, such as one of its `urlBuilder`, with the code `failed`.
function Call.failureOf(raised)
    if type(raised) == 'table' and raised.code ~= nil and raised.message ~= nil then
        return raised
    end
    return {code = 'failed', message = tostring(raised)}
end

-- Returns the promise of the call with its deadline of `milliseconds` and the `owner` and `cancel` of `options`.
function Call:start(milliseconds, options)
    local watcher = timer.waitAsync(milliseconds / 1000, {owner = options.owner, cancel = options.cancel, processMode = 'always', unscaled = true})
    return async.promise(function()
        local first = async.race({self.ended, watcher}):await()
        if not self:isSettled() and first ~= nil then
            self:stop('timeout', string.format('The call "%s" did not finish within %g milliseconds.', self.name, milliseconds))
        elseif not self:isSettled() then
            self:stop('cancelled', string.format('The call "%s" was cancelled.', self.name))
        end
        if self.outcome.failure ~= nil then
            error(self.outcome.failure, 0)
        end
        return self.outcome.value
    end)
end

function Call:stop(code, message)
    if self:isSettled() then
        return
    end
    self:reject(code, message)
    if self.abort ~= nil then
        self.abort(code)
    end
end

return Call
